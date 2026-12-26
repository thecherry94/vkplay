// Textures that get finer and coarser while somebody walks: only what one sees from here is on the card. What is wanted texture_wishes.h works out; here it
// is read, brought to the card a little in every frame, and put into the table.
//
// Nobody ever waits. Threads do all that can take long: think about what is wanted, read the cache's files (texture_cache.h, where the coarse levels lie first),
// make images and throw them away. A frame copies a few megabytes at most, and if a thread holds the lock just then, it goes on without. Until a level has
// arrived the picture is a little blurred, no more. A texture is exchanged as a whole: a new image with other levels, filled over some frames, and once it is complete the table
// points to it. Each frame in flight has a table of its own, so no table changes while the card reads it.
#pragma once

#include "base/buffer.h"
#include "base/image.h"
#include "base/model.h"
#include "base/texture_stream_steps.h"
#include "base/texture_table.h"
#include "base/texture_wishes.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

// What the stream has to know of a texture of the model.
struct StreamedTexture {
    std::string key;                        // its file in the cache; empty: it stays as it is
    TextureFormat format = TextureFormat::Bc7;
    bool srgb = false, whole = false;       // whole: rays look for holes in it, at its finest level
    uint32_t width = 0, height = 0;         // of its finest level
    uint32_t number = 0;                    // in the table
    VkSampler sampler = VK_NULL_HANDLE;
    struct Wearer {
        uint32_t material = 0, place = 0;   // place: which of the four in GpuMaterial::texture_sizes
    };
    std::vector<Wearer> worn_by;            // who has to be told its new size
};
// From this level on a texture is always there: 64 texels wide.
constexpr uint8_t stream_tail(uint32_t width, uint32_t height)
{
    uint8_t level = 0;
    for (uint32_t side = width > height ? width : height; side > 64; side /= 2) ++level;
    return level;
}

// What TextureStream::create wants to know, of a model that is on the card.
struct StreamedModel {
    std::vector<StreamedTexture> textures;
    std::vector<uint8_t> there;
    TextureSpots spots;
    std::vector<uint32_t> sizes;            // GpuMaterial::texture_sizes
};
StreamedModel streamed_model(const ModelData& data, const Model& model);

// For whoever has opened a model with the coarse levels only (PictureSettings::coarse) and finds that all of them would fit easily: what they take as a whole, and the
// reading of all that is missing. False: something was not there any more, and stays coarse.
uint64_t textures_as_a_whole(const ModelData& data);
bool textures_load_rest(ModelData& data, const std::filesystem::path& cache);
constexpr uint64_t kWorthStreaming = uint64_t{300} << 20;   // bytes: below that nothing is gained, and from a cold disk one would see a blur for nothing

constexpr size_t kStreamedPerFrame = size_t{4} << 20;       // bytes copied in one frame at most

class TextureStream {
public:
    struct Settings {
        std::filesystem::path cache;
        uint64_t memory = uint64_t{512} << 20;      // for all textures together
        float ahead = 1.0f;                         // seconds that whoever moves is thought ahead
        uint32_t mistake = 0;                       // 852: the files are gone, 854: materials are not told
        // Without a window a second in the scene is not one by the clock: a film takes much longer to write than to watch, and its disk would seem faster than any. So what was
        // read arrives when as much time has passed in the scene as reading took by the clock.
        bool film = false;
        bool patient = false;                       // each frame waits until all that is wanted has arrived: for tests, whose pictures must not depend on a disk
    };
    bool create(Gpu& gpu, StreamedModel model, Settings settings);
    struct Where {
        glm::vec3 eye = {}, moves = {};             // metres a second
        glm::vec3 ahead = {};                       // which way the camera looks
        float pixels = 1000;                        // TextureViewer::pixels
        float seconds = 0;                          // since the frame before
        std::span<const ModelDraw> draws;           // with the boxes of where things are now
        uint32_t first_moving = 0;                  // the first instance that can move
    };
    // Once per frame, before anything in it reads textures. Records copies; images: those of the model, by texture.
    void frame(Gpu& gpu, VkCommandBuffer cmd, uint32_t slot, uint64_t number, TextureTable& table, std::vector<GpuImage>& images, const GpuBuffer& materials, const Where& where);
    // Before the first picture of a window: waits until nothing that one sees is more than a level too coarse, which nobody notices, or until so many seconds are over. On a disk
    // that has to look for everything the rest comes while one looks. What is copied goes to the card at once, in command buffers of its own. Seconds that it took.
    float first_look(Gpu& gpu, TextureTable& table, std::vector<GpuImage>& images, const GpuBuffer& materials, Where where, float most_seconds);
    bool in_a_window() const { return !settings_.patient && !settings_.film; }
    // From any thread: this texture, which was shown uncompressed (TextureFinisher), is in the cache now.
    void now_cached(uint32_t texture, const std::string& key, TextureFormat format);
    bool patient() const { return settings_.patient; }
    void destroy(Gpu& gpu);                         // the card is idle
    ~TextureStream() { stop(); }

    struct Facts {
        uint64_t bytes = 0, fetched = 0;            // on the card now; read so far
        uint32_t behind = 0, on_their_way = 0;      // coarser than wanted; of these, being fetched
        uint32_t seen_coarse = 0;                   // in front of the camera, not tiny, and more than one level coarser than wanted. As of the last thought
        uint32_t looks = 0;                         // thoughts so far
        uint32_t exchanged = 0, failed = 0;
        uint32_t renewed = 0;                       // of those exchanged: shown uncompressed before (now_cached)
        uint64_t most_in_a_frame = 0;
        uint8_t coarser = 0;                        // TexturePlan::coarser
        // Whoever looks closely could see a texture get finer if it is too coarse for where the camera is now, not only for where it will be. Counted
        // from when everything had arrived for the first time.
        uint32_t thoughts = 0, late = 0;            // how often that was looked at, and how often there was one
        uint32_t most_late = 0;                     // textures at once
        float opened = 0;                           // seconds until everything had arrived for the first time; 0: not yet
        float longest_thought = 0;                  // milliseconds
        float longest_frame = 0;                    // milliseconds that `frame` took of the thread that draws
        uint64_t longest_at = 0;                    // in which frame
    };
    Facts facts() const;                            // as of the last frame that got the lock

private:
    struct Arrival {
        TextureExchange exchange;
        GpuImage image;
        bool good = false;
        double when = 0;                            // seconds of the scene: not before (Settings::film)
    };
    struct Question {
        Where where;
        std::vector<MovedBox> moved;
    };
    struct Retired {
        GpuImage image;
        uint64_t last_used = 0;                     // number of the frame that may still have read it
    };
    void work(Gpu& gpu, uint32_t thread);
    void think(std::unique_lock<std::mutex>& lock);
    void fetch(Gpu& gpu, uint32_t thread, TextureOrder order, std::unique_lock<std::mutex>& lock);
    void finish_one(VkCommandBuffer cmd, uint64_t number, std::vector<GpuImage>& images, Arrival& arrival);
    void tell_done();
    static Question question(const Where& where);
    void tell_materials(VkCommandBuffer cmd, const GpuBuffer& materials);
    void stop();

    Settings settings_;
    std::vector<StreamedTexture> textures_;         // key and format may change (now_cached), before anybody is told to fetch it; all else never does after create
    std::vector<float> sizes_;
    TextureSpots spots_;
    // Only the thread that draws:
    std::vector<uint32_t> packed_sizes_;            // GpuMaterial::texture_sizes of each material
    std::vector<uint64_t> held_;                    // bytes of each texture on the card
    std::vector<uint32_t> resized_;                 // materials of which it is another now
    GpuBuffer staging_[kFramesInFlight];
    std::deque<Arrival> arriving_;                  // being copied, one after the other
    std::vector<uint32_t> stale_[kFramesInFlight];  // textures whose entry in this slot's table is out of date
    std::vector<Retired> retired_;
    std::atomic<double> scene_now_ = 0;             // seconds of the scene; the threads read it
    float waited_ = 0;                              // seconds since the threads were last asked to think
    std::vector<std::pair<uint32_t, uint8_t>> done_;        // texture, level: to be told to the threads
    Facts facts_;

    // What the threads have been at since the frame before, for the log when a frame was slow: is it their doing? No lock.
    enum Doing : int { Thinks, Reads, MakesImage, GivesBack, Nothing };
    struct AtWork {
        std::atomic<int> what = Nothing;
        std::atomic<int64_t> since = 0;             // microseconds
        double free_at = 0;                         // seconds of the scene until which it has been reading (Settings::film)
    } at_work_[2];
    std::atomic<int64_t> longest_[Nothing] = {};    // microseconds, of what has ended
    void now_at(uint32_t thread, Doing what);
    void say_if_slow(uint64_t number);
    int64_t frame_before_ = 0;                      // when that began
    uint32_t slow_frames_ = 0;

    std::mutex mutex_;                              // for all below. The thread that draws only tries it
    std::condition_variable wake_, all_there_;
    std::vector<TextureLevels> levels_;
    std::optional<Question> asked_;                 // think about this
    float since_ = 0;                               // seconds since the last thought
    bool thinking_ = false, ended_ = false;
    uint8_t coarser_ = 0;
    uint32_t behind_ = 0, busy_ = 0, failed_ = 0, seen_coarse_ = 0, looks_ = 0;
    Facts seen_;                                    // those about being late
    float clock_ = 0;                               // seconds of the scene
    uint64_t fetched_ = 0;
    std::deque<TextureOrder> orders_;
    std::deque<Arrival> read_;
    std::vector<GpuImage> rubbish_;
    std::vector<std::jthread> threads_;             // last, so that they end before what they use
};
