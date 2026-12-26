#include "base/texture_stream.h"

#include "base/compact_triangles.h"
#include "base/log.h"
#include "base/model.h"
#include "base/platform.h"
#include "base/texture_cache.h"
#include "base/upload.h"
#include "base/vk_util.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <utility>

namespace {

constexpr float kBetweenThoughts = 0.1f;        // seconds
constexpr uint32_t kThreads = 2;                // a disk serves one after the other anyway

uint32_t halved(uint32_t side, uint32_t times) { return std::max(side >> times, 1u); }

}   // namespace

// book-begin: streamed-model
StreamedModel streamed_model(const ModelData& data, const Model& model)
{
    StreamedModel out = {.spots = texture_spots(data)};
    std::vector<bool> leaves(data.textures.size());
    const auto of = [](const MaterialData& m) { return std::array{m.tex_base_color, m.tex_metal_rough, m.tex_normal, m.tex_emissive, m.tex_occlusion}; };
    for (const NodeData& node : data.nodes) {
        if (!node.travels && node.skin == kNoSkin) continue;
        const MeshRange& mesh = data.meshes[node.mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            for (const int t : of(data.materials[data.primitives[mesh.first_primitive + i].material])) if (t >= 0) leaves[static_cast<size_t>(t)] = true;
        }
    }
    for (size_t t = 0; t < data.textures.size(); ++t) {
        const TextureData& x = data.textures[t];
        out.textures.push_back({.key = x.cached, .format = x.baked.format, .srgb = x.srgb, .whole = (x.role.uses & kUseMask) != 0 || leaves[t], .width = x.width, .height = x.height,
                                .number = model.texture_places[t].number, .sampler = model.texture_places[t].sampler});
        out.there.push_back(x.coarse);
    }
    for (uint32_t m = 0; m < data.materials.size(); ++m) {
        out.sizes.push_back(pack_texture_sizes(data, data.materials[m]));
        const auto textures = of(data.materials[m]);
        for (uint32_t place = 0; place < 4; ++place) if (textures[place] >= 0) out.textures[static_cast<size_t>(textures[place])].worn_by.push_back({m, place});
    }
    return out;
}
// book-end: streamed-model

bool TextureStream::create(Gpu& gpu, StreamedModel model, Settings settings)
{
    textures_ = std::move(model.textures);
    spots_ = std::move(model.spots);
    packed_sizes_ = std::move(model.sizes);
    settings_ = std::move(settings);
    for (GpuBuffer& staging : staging_) {
        if (!buffer_create(gpu, kStreamedPerFrame, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)) return false;
    }
    for (size_t t = 0; t < textures_.size(); ++t) {
        const StreamedTexture& x = textures_[t];
        TextureLevels levels = {.tail = stream_tail(x.width, x.height), .there = model.there[t], .coming = model.there[t], .whole = x.whole, .fixed = x.key.empty()};
        for (uint32_t w = x.width, h = x.height;; w = halved(w, 1), h = halved(h, 1)) {
            levels.bytes.push_back(static_cast<uint32_t>(level_bytes(x.format, w, h)));
            if (w == 1 && h == 1) break;
        }
        held_.push_back(bytes_from(levels, levels.there));
        facts_.bytes += held_.back();
        levels_.push_back(std::move(levels));
        sizes_.push_back(std::sqrt(static_cast<float>(x.width) * static_cast<float>(x.height)));
    }
    for (uint32_t i = 0; i < kThreads; ++i) threads_.emplace_back([this, &gpu] { work(gpu); });
    return true;
}

// ---- The threads ----------------------------------------------------------------

void TextureStream::work(Gpu& gpu)
{
    thread_steps_back();
    std::unique_lock lock(mutex_);
    while (true) {
        wake_.wait(lock, [&] { return ended_ || !rubbish_.empty() || !orders_.empty() || (asked_ && !thinking_); });
        if (ended_) return;
        if (!rubbish_.empty()) {
            // Giving memory back to the driver can take milliseconds.
            std::vector<GpuImage> old = std::exchange(rubbish_, {});
            lock.unlock();
            for (GpuImage& image : old) image_destroy(gpu, image);
            lock.lock();
        } else if (!orders_.empty()) {
            const TextureOrder order = orders_.front();
            orders_.pop_front();
            fetch(gpu, order, lock);
        } else {
            think(lock);
        }
        if (orders_.empty() && busy_ == 0 && !thinking_ && !asked_) all_there_.notify_all();
    }
}

// book-begin: think
// What is wanted from where somebody is now. Everything that takes time happens without the lock.
void TextureStream::think(std::unique_lock<std::mutex>& lock)
{
    const Where where = *std::exchange(asked_, std::nullopt);
    const float seconds = std::exchange(since_, 0.0f);
    std::vector<TextureLevels> levels = levels_;
    thinking_ = true;
    lock.unlock();

    const auto started = std::chrono::steady_clock::now();
    const std::vector<uint8_t> wishes = texture_wishes(spots_, sizes_, {where.eye, where.eye + where.moves * settings_.ahead, where.pixels});
    const std::vector<uint8_t> needed = texture_wishes(spots_, sizes_, {where.eye, where.eye, where.pixels});
    uint32_t behind = 0, late = 0;
    for (size_t t = 0; t < levels.size(); ++t) {
        TextureLevels& x = levels[t];
        const uint8_t want = x.fixed ? x.there : x.whole ? uint8_t{0} : std::min(wishes[t], x.tail);
        x.idle = x.there < want ? x.idle + seconds : 0;
        behind += x.there > want;
        late += !x.fixed && x.there > (x.whole ? uint8_t{0} : std::min(needed[t], x.tail));
    }
    const TexturePlan plan = texture_plan(levels, wishes, settings_.memory);
    const float took = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - started).count();

    lock.lock();
    thinking_ = false;
    clock_ += seconds;
    seen_.longest_thought = std::max(seen_.longest_thought, took);
    if (seen_.opened > 0) {
        ++seen_.thoughts;
        seen_.late += late > 0;
        seen_.most_late = std::max(seen_.most_late, late);
    } else if (late == 0) {
        seen_.opened = std::max(clock_, 0.001f);
    }
    for (size_t t = 0; t < levels.size(); ++t) levels_[t].idle = levels[t].idle;
    // Meanwhile the thread that draws may have finished an exchange, but only this one here begins any. So what is ordered now was at rest and still is.
    for (const auto* orders : {&plan.fetch, &plan.drop}) {
        for (const TextureOrder& order : *orders) {
            levels_[order.texture].coming = order.first;
            orders_.push_back(order);
        }
    }
    coarser_ = plan.coarser;
    behind_ = behind;
    if (orders_.size() > 1) wake_.notify_all();
}
// book-end: think

// book-begin: fetch
void TextureStream::fetch(Gpu& gpu, TextureOrder order, std::unique_lock<std::mutex>& lock)
{
    const StreamedTexture& x = textures_[order.texture];
    ++busy_;
    lock.unlock();
    Arrival a = {.exchange = {.texture = order.texture, .first = order.first}};
    TextureImage& image = a.exchange.data;
    CachedPart part = {.first = order.first};
    a.good = settings_.mistake != 852 && texture_cache_load_from(settings_.cache, x.key, part, image);
    // Another picture than the one the scene was opened with: somebody has been at the cache.
    a.good = a.good && image.format == x.format && image.srgb == x.srgb && image.levels[0].width == halved(x.width, order.first) && image.levels[0].height == halved(x.height, order.first) &&
             texture_image_problem(image).empty();
    a.good = a.good && image_create(gpu, {.extent = {image.levels[0].width, image.levels[0].height},
                                          .format = texture_vk_format(image.format, image.srgb),
                                          .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                          .mip_levels = static_cast<uint32_t>(image.levels.size())}, a.image);
    lock.lock();
    --busy_;
    fetched_ += image.bytes.size();
    if (a.good) {
        read_.push_back(std::move(a));
        return;
    }
    // It stays as it is, and nobody asks again.
    if (a.image.image) rubbish_.push_back(a.image);
    levels_[order.texture].coming = levels_[order.texture].there;
    levels_[order.texture].fixed = true;
    if (failed_++ == 0) log_warn("a texture could not be fetched and stays as coarse as it is ({}); others that follow are only counted", x.key);
}
// book-end: fetch

// ---- The thread that draws ------------------------------------------------------

// book-begin: exchange
void TextureStream::finish_one(VkCommandBuffer cmd, uint64_t number, std::vector<GpuImage>& images, Arrival& a)
{
    const uint32_t t = a.exchange.texture;
    image_barrier(cmd, a.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    // The frames before may still read the old one, and tables point to it that are not this frame's.
    retired_.push_back({std::exchange(images[t], a.image), number});
    for (std::vector<uint32_t>& stale : stale_) stale.push_back(t);
    // Rays work out from the size of a texture which level they read.
    const uint32_t side = pack_texture_side(a.image.extent.width, a.image.extent.height);
    for (const StreamedTexture::Wearer& w : textures_[t].worn_by) {
        if (settings_.mistake == 854) break;
        uint32_t& sizes = packed_sizes_[w.material];
        sizes = (sizes & ~(255u << (8 * w.place))) | side << (8 * w.place);
        resized_.push_back(w.material);
    }
    done_.push_back({t, a.exchange.first});
    ++facts_.exchanged;
    facts_.bytes -= held_[t];
    held_[t] = a.exchange.data.bytes.size();
    facts_.bytes += held_[t];
}

// The card writes this in its turn, after the frames before have read it. Each material once: two of its textures may have changed.
void TextureStream::tell_materials(VkCommandBuffer cmd, const GpuBuffer& materials)
{
    if (resized_.empty()) return;
    std::ranges::sort(resized_);
    resized_.erase(std::ranges::unique(resized_).begin(), resized_.end());
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    for (const uint32_t m : resized_) {
        vkCmdUpdateBuffer(cmd, materials.buffer, m * sizeof(GpuMaterial) + offsetof(GpuMaterial, texture_sizes), sizeof(uint32_t), &packed_sizes_[m]);
    }
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT);
    resized_.clear();
}
// book-end: exchange

// book-begin: stream-frame
void TextureStream::frame(Gpu& gpu, VkCommandBuffer cmd, uint32_t slot, uint64_t number, TextureTable& table, std::vector<GpuImage>& images, const GpuBuffer& materials, const Where& where)
{
    // What no frame can be reading any more, and no table points to.
    std::vector<GpuImage> old;
    std::erase_if(retired_, [&](const Retired& r) {
        const bool gone = number >= r.last_used + kFramesInFlight;
        if (gone) old.push_back(r.image);
        return gone;
    });

    // A word with the threads, if they have time. If not: in the next frame.
    std::unique_lock lock(mutex_, std::defer_lock);
    if (settings_.patient) {
        lock.lock();
        // So many frames, so many thoughts, and all that was ordered has been read: the same pictures on every computer.
        for (const auto& [t, level] : done_) levels_[t].there = level;
        done_.clear();
        asked_ = where, since_ += where.seconds;
        wake_.notify_all();
        all_there_.wait(lock, [&] { return !asked_ && !thinking_ && orders_.empty() && busy_ == 0; });
        std::ranges::sort(read_, {}, [](const Arrival& a) { return a.exchange.texture; });
    }
    waited_ += where.seconds;
    if (lock.owns_lock() || lock.try_lock()) {
        for (const auto& [t, level] : done_) levels_[t].there = level;
        done_.clear();
        for (; !read_.empty(); read_.pop_front()) arriving_.push_back(std::move(read_.front()));
        rubbish_.insert(rubbish_.end(), old.begin(), old.end());
        old.clear();
        if (!settings_.patient && !asked_ && !thinking_ && waited_ >= kBetweenThoughts) asked_ = where, since_ += std::exchange(waited_, 0.0f);
        const uint32_t exchanged = facts_.exchanged;
        const uint64_t bytes = facts_.bytes, most = facts_.most_in_a_frame;
        facts_ = seen_;
        facts_.exchanged = exchanged, facts_.bytes = bytes, facts_.most_in_a_frame = most;
        facts_.behind = behind_, facts_.coarser = coarser_, facts_.failed = failed_, facts_.fetched = fetched_;
        facts_.on_their_way = static_cast<uint32_t>(orders_.size()) + busy_;
        const bool work = !rubbish_.empty() || asked_;
        lock.unlock();
        if (work) wake_.notify_one();
    } else {
        for (const GpuImage& image : old) retired_.push_back({image, 0});       // the next frame tries again
    }

    size_t used = 0;
    std::vector<TextureCopy> copies;
    while (!arriving_.empty()) {
        Arrival& a = arriving_.front();
        if (!a.exchange.begun) {
            image_barrier(cmd, a.image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT,
                          VK_ACCESS_2_TRANSFER_WRITE_BIT);
        }
        copies.clear();
        const bool complete = texture_exchange_step(a.exchange, kStreamedPerFrame, used, copies);
        for (const TextureCopy& c : copies) {
            buffer_write(gpu, staging_[slot], a.exchange.data.bytes.data() + c.from, c.size, c.to);
            const VkBufferImageCopy region = {
                .bufferOffset = c.to,
                .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, c.level, 0, 1},
                .imageOffset = {0, static_cast<int32_t>(c.y), 0},
                .imageExtent = {c.width, c.height, 1},
            };
            vkCmdCopyBufferToImage(cmd, staging_[slot].buffer, a.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        }
        if (!complete) break;
        finish_one(cmd, number, images, a);
        arriving_.pop_front();
    }
    tell_materials(cmd, materials);
    facts_.most_in_a_frame = std::max<uint64_t>(facts_.most_in_a_frame, used);

    // This frame's table: the last frame that read it is done.
    for (const uint32_t t : stale_[slot]) texture_table_set(gpu, table, slot, textures_[t].number, images[t].view, textures_[t].sampler);
    stale_[slot].clear();
}
// book-end: stream-frame

TextureStream::Facts TextureStream::facts() const { return facts_; }

void TextureStream::stop()
{
    {
        const std::lock_guard lock(mutex_);
        ended_ = true;
    }
    wake_.notify_all();
    threads_.clear();
}

void TextureStream::destroy(Gpu& gpu)
{
    stop();
    for (GpuBuffer& staging : staging_) buffer_destroy(gpu, staging);
    for (Retired& r : retired_) image_destroy(gpu, r.image);
    for (GpuImage& image : rubbish_) image_destroy(gpu, image);
    for (auto* arrivals : {&arriving_, &read_}) {
        for (Arrival& a : *arrivals) image_destroy(gpu, a.image);
        arrivals->clear();
    }
    retired_.clear(), rubbish_.clear();
}
