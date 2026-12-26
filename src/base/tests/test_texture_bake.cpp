// Mip levels, compression, the cache on disk, and the plan for the upload.
// No GPU. Damaged and hostile files are part of it.
//   test_texture_bake <scratch folder>
#include "base/platform.h"
#include "base/share_work.h"
#include "base/texture_bake.h"
#include "base/texture_cache.h"
#include "base/texture_stream.h"
#include "base/texture_finisher.h"
#include "base/upload_plan.h"
#include "base/model_data.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <stdexcept>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

void expect(const char* what, const std::string& got, const char* want)
{
    if (!got.empty() && got.find(want) != std::string::npos) return;
    std::printf("FAIL %s: expected '%s', got '%s'\n", what, want, got.c_str());
    ++g_failures;
}

struct Picture {
    uint32_t width, height;
    std::vector<uint8_t> rgba;
    Pixels pixels() const { return {rgba.data(), width, height}; }
};
Picture picture(uint32_t width, uint32_t height, const std::function<glm::ivec4(uint32_t, uint32_t)>& color)
{
    Picture p = {width, height, {}};
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const glm::ivec4 c = color(x, y);
            for (int i = 0; i < 4; ++i) p.rgba.push_back(static_cast<uint8_t>(c[i]));
        }
    }
    return p;
}

std::vector<uint8_t> level_of(const Picture& p, bool srgb, const TextureRole& role, size_t level, const Picture* normals = nullptr)
{
    return texture_decode(texture_bake(p.pixels(), srgb, role, normals ? normals->pixels() : Pixels{}, false), level);
}

// ---- What the small levels hold --------------------------------------------------

void levels()
{
    // Black and white in equal parts is half the light: 188 in sRGB, not 128.
    const Picture board = picture(4, 4, [](uint32_t x, uint32_t y) { return glm::ivec4(glm::ivec3((x + y) % 2 * 255), 255); });
    CHECK(level_of(board, true, {.uses = kUseColor}, 1)[0] == 188);
    CHECK(level_of(board, true, {.uses = kUseColor}, 2)[0] == 188);
    CHECK(level_of(board, false, {.uses = kUseOcclusion}, 1)[0] == 128);

    // Three texels become one: each counts a third, not the first two a half.
    const Picture three = picture(3, 1, [](uint32_t x, uint32_t) { return glm::ivec4(x == 2 ? 255 : 0, 0, 0, 255); });
    CHECK(level_of(three, false, {.uses = kUseOcclusion}, 1)[0] == 85);

    // A hole's colour does not bleed into the leaf beside it.
    const Picture leaf = picture(4, 4, [](uint32_t x, uint32_t) { return x % 2 ? glm::ivec4(0, 200, 0, 255) : glm::ivec4(255, 0, 255, 0); });
    const std::vector<uint8_t> green = level_of(leaf, true, {.uses = kUseColor | kUseMask}, 1);
    CHECK(green[0] < 20 && green[1] > 195);

    // Two slopes in opposite directions: flat on average, and of length 1.
    const Picture ridge = picture(4, 4, [](uint32_t x, uint32_t) { return glm::ivec4(x % 2 ? 218 : 38, 128, 218, 255); });
    const std::vector<uint8_t> flat = level_of(ridge, false, {.uses = kUseNormal}, 1);
    CHECK(std::abs(flat[0] - 128) <= 1 && std::abs(flat[1] - 128) <= 1 && flat[2] >= 254);

    // The same ridges make a smooth surface look rough from afar, and a flat
    // normal map leaves it alone.
    const Picture smooth = picture(4, 4, [](uint32_t, uint32_t) { return glm::ivec4(0, 51, 255, 255); });
    const Picture level = picture(4, 4, [](uint32_t, uint32_t) { return glm::ivec4(128, 128, 255, 255); });
    const TextureRole rough = {.uses = kUseMetalRough, .normal_map = 0};
    CHECK(level_of(smooth, false, rough, 0, &ridge)[1] == 51);
    CHECK(level_of(smooth, false, rough, 1, &ridge)[1] > 150);
    CHECK(std::abs(level_of(smooth, false, rough, 1, &level)[1] - 51) <= 1);
    CHECK(level_of(smooth, false, rough, 1, &ridge)[2] == 255);
    // A normal map of another size.
    const Picture fine = picture(16, 16, [](uint32_t x, uint32_t) { return glm::ivec4(x % 2 ? 218 : 38, 128, 218, 255); });
    CHECK(level_of(smooth, false, rough, 1, &fine)[1] > 150);

    // Coverage: fine foliage, of which a quarter is solid. Plain averages
    // would leave none of it: they all come close to one half.
    std::mt19937 random(5);
    const TextureRole foliage = {.uses = kUseColor | kUseMask, .alpha_cutoff = 0.75f};
    const Picture grass = picture(256, 256, [&](uint32_t, uint32_t) { return glm::ivec4(0, 200, 0, random() % 256); });
    const auto share = [](const std::vector<uint8_t>& rgba) {
        size_t solid = 0;
        for (size_t i = 3; i < rgba.size(); i += 4) solid += rgba[i] >= 0.75 * 255;
        return static_cast<double>(solid) * 4 / static_cast<double>(rgba.size());
    };
    const double whole = share(grass.rgba);
    for (size_t i = 1; i < 6; ++i) {
        const double now = share(level_of(grass, true, foliage, i));
        if (std::abs(now - whole) > 0.05) {
            std::printf("FAIL level %zu: %.3f of the texels are solid instead of %.3f\n", i, now, whole);
            ++g_failures;
        }
    }
    // A stripe: only three different values of alpha in the next level.
    const Picture stripes = picture(64, 64, [&](uint32_t x, uint32_t) { return glm::ivec4(0, 200, 0, x % 8 < 3 ? 255 : 0); });
    CHECK(share(level_of(stripes, true, foliage, 1)) == 0.5 || share(level_of(stripes, true, foliage, 1)) == 0.25);
    // All holes, all solid, and one texel: nothing to scale, nothing to divide by.
    for (int alpha : {0, 255}) {
        const Picture even = picture(8, 2, [&](uint32_t, uint32_t) { return glm::ivec4(10, 20, 30, alpha); });
        CHECK(level_of(even, true, {.uses = kUseColor | kUseMask}, 1)[3] == alpha);
    }
    CHECK(level_of(picture(1, 1, [](uint32_t, uint32_t) { return glm::ivec4(9, 8, 7, 6); }), true, {}, 0) == (std::vector<uint8_t>{9, 8, 7, 6}));
}

void compression()
{
    const Picture waves = picture(130, 66, [](uint32_t x, uint32_t y) {
        return glm::ivec4(128 + 100 * std::sin(x * 0.11), 128 + 100 * std::sin(y * 0.13), 128 + 90 * std::cos((x + y) * 0.07), 255);
    });
    const struct {
        TextureRole role;
        TextureFormat format;
        int channels;
        double least;
    } cases[] = {{{.uses = kUseColor}, TextureFormat::Bc7, 3, 38}, {{.uses = kUseOcclusion}, TextureFormat::Bc4, 1, 45}};
    for (const auto& c : cases) {
        const TextureImage one = texture_bake(waves.pixels(), false, c.role, {}, true, 1);
        CHECK(one.format == c.format);
        CHECK(texture_image_problem(one).empty());
        CHECK(texture_bake(waves.pixels(), false, c.role, {}, true, 7).bytes == one.bytes);   // threads change nothing
        const std::vector<uint8_t> back = texture_decode(one, 0);
        double squares = 0;
        for (size_t i = 0; i < back.size(); ++i) {
            if (int(i % 4) < c.channels) squares += std::pow(double(back[i]) - waves.rgba[i], 2);
        }
        const double psnr = 10 * std::log10(255.0 * 255.0 * double(back.size() / 4 * c.channels) / std::max(squares, 1e-9));
        std::printf("%s: %.1f dB\n", format_name(c.format), psnr);
        CHECK(psnr > c.least);
    }
    CHECK(texture_format({.uses = kUseNormal}, 65, 64, true) == TextureFormat::Bc5);
    CHECK(texture_format({.uses = kUseNormal | kUseColor}, 65, 64, true) == TextureFormat::Bc7);   // needs all channels
    CHECK(texture_format({.uses = kUseNormal}, 64, 64, true) == TextureFormat::Rgba8);
    CHECK(texture_format({.uses = kUseColor}, 512, 512, false) == TextureFormat::Rgba8);
    CHECK(level_bytes(TextureFormat::Bc7, 1, 1) == 16 && level_bytes(TextureFormat::Bc4, 5, 4) == 16);
}

// ---- Files ------------------------------------------------------------------------

bool same(const TextureImage& a, const TextureImage& b)
{
    return a.format == b.format && a.srgb == b.srgb && a.bytes == b.bytes && a.levels.size() == b.levels.size() &&
           a.levels[0].width == b.levels[0].width && a.levels[0].height == b.levels[0].height;
}

// A part of a chain of levels: the one from level `first` on.
TextureImage from_level(const TextureImage& image, size_t first)
{
    TextureImage part = texture_image_layout(image.format, image.srgb, image.levels[first].width, image.levels[first].height);
    for (size_t i = 0; i < part.levels.size(); ++i) {
        const TextureLevel& from = image.levels[first + i];
        std::copy_n(image.bytes.begin() + static_cast<std::ptrdiff_t>(from.offset), from.size, part.bytes.begin() + static_cast<std::ptrdiff_t>(part.levels[i].offset));
    }
    return part;
}

// Reading only the beginning of a file.
void short_reads(const std::filesystem::path& scratch)
{
    const Picture p = picture(300, 70, [](uint32_t x, uint32_t y) { return glm::ivec4(x * 3, y * 2, x + y, 255); });
    const std::filesystem::path folder = scratch / "short";
    std::filesystem::remove_all(folder);
    TextureImage out;
    size_t needed = 0;
    const auto read_from = [&](std::span<const uint8_t> file, uint32_t first) {
        CachedPart part = {.first = first};
        return ktx2_read_from(file, part, out, needed);
    };
    const auto load_from = [&](const char* key, uint32_t first) {
        CachedPart part = {.first = first};
        return texture_cache_load_from(folder, key, part, out);
    };
    for (bool compress : {false, true}) {
        const TextureImage image = texture_bake(p.pixels(), true, {.uses = kUseColor}, {}, compress);
        const std::vector<uint8_t> file = ktx2_write(image);
        texture_cache_store(folder, "a", image);
        size_t before = file.size() + 1;
        for (uint32_t first = 0; first < image.levels.size(); ++first) {
            const TextureImage want = from_level(image, first);
            CHECK(read_from(file, first).empty() && same(want, out));
            CHECK(needed < before && needed <= file.size() && (first > 0 || needed == file.size()));       // the coarser, the less
            before = needed;
            CHECK(read_from({file.data(), needed}, first).empty() && same(want, out));    // it needs no byte more than it says
            CHECK(read_from({file.data(), needed - 1}, first).empty() && out.levels.empty() && needed == before);
            CHECK(load_from("a", first) && same(want, out));
        }
        CHECK(!read_from(file, static_cast<uint32_t>(image.levels.size())).empty());
        CHECK(!load_from("a", 99) && !load_from("b", 0));

        // The first level that is no larger than so many texels, whatever the size of the texture is.
        for (const auto& [side, first] : {std::pair{64u, 3u}, {300u, 0u}, {299u, 1u}, {37u, 3u}, {36u, 4u}, {1u, 8u}}) {
            CachedPart part = {.first = 77, .side = side};
            CHECK(texture_cache_load_from(folder, "a", part, out) && part.first == first && part.width == 300 && part.height == 70 && same(from_level(image, first), out));
        }

        // A wrong bit is noticed by whoever reads that level, and by nobody else.
        std::vector<uint8_t> wrong = file;
        wrong[wrong.size() - 1] ^= 1;                                          // of the largest level
        expect("a wrong bit", read_from(wrong, 0), "checksum");
        CHECK(out.levels.empty() && read_from(wrong, 1).empty() && same(from_level(image, 1), out));
        // Cut off: what is still there can be used.
        std::filesystem::resize_file(folder / "a.ktx2", file.size() - 1);
        CHECK(!load_from("a", 0) && load_from("a", 1));

        // A file from before there were sums for single levels: read whole, once.
        std::vector<uint8_t> old = file;
        const std::string name = "vkplayLevels";
        const auto at = std::search(old.begin(), old.end(), name.begin(), name.end());
        CHECK(at != old.end());
        *at = 'V';
        CHECK(ktx2_read(old, out).empty() && same(image, out));
        CHECK(read_from(old, 2) == kNoLevelSums);
        std::ofstream(folder / "a.ktx2", std::ios::binary).write(reinterpret_cast<const char*>(old.data()), static_cast<std::streamsize>(old.size()));
        CHECK(load_from("a", 2) && same(from_level(image, 2), out));
        std::vector<uint8_t> now;
        CHECK(read_file(folder / "a.ktx2", now) && now == file);

        // Anything at all.
        std::mt19937 random(12);
        for (int round = 0; round < 20'000; ++round) {
            std::vector<uint8_t> any(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(std::min<size_t>(file.size(), 1500)));
            for (int i = 0; i < 4; ++i) any[random() % 700] = static_cast<uint8_t>(random());
            const std::string problem = read_from(any, static_cast<uint32_t>(random() % 11));
            if (!out.levels.empty()) CHECK(problem.empty() && texture_image_problem(out).empty());
            CHECK(needed < size_t{2} << 30);
        }
    }
}

void damaged_files(const std::filesystem::path& scratch)
{
    const Picture p = picture(70, 100, [](uint32_t x, uint32_t y) { return glm::ivec4(x * 3, y * 2, x + y, 255); });
    TextureImage out;
    for (bool srgb : {false, true}) {
        for (TextureRole role : {TextureRole{.uses = kUseColor}, TextureRole{.uses = kUseNormal}, TextureRole{.uses = kUseOcclusion}}) {
            for (bool compress : {false, true}) {
                if (srgb && role.uses != kUseColor) continue;
                const TextureImage image = texture_bake(p.pixels(), srgb, role, {}, compress);
                CHECK(ktx2_read(ktx2_write(image), out).empty());
                CHECK(same(image, out));
            }
        }
    }
    const TextureImage image = texture_bake(p.pixels(), true, {.uses = kUseColor}, {}, true);
    const std::vector<uint8_t> good = ktx2_write(image);
    const auto broken = [&](const char* what, const char* want, size_t at, uint64_t value, int bytes) {
        std::vector<uint8_t> file = good;
        for (int i = 0; i < bytes; ++i) file[at + i] = static_cast<uint8_t>(value >> (8 * i));
        expect(what, ktx2_read(file, out), want);
        CHECK(out.bytes.empty());
    };
    broken("identifier", "not a KTX2", 0, 0, 1);
    broken("format", "format", 12, 131, 4);
    broken("width 0", "size", 20, 0, 4);
    broken("huge width", "size", 20, 0xffffffff, 4);
    broken("largest size allowed", "", 20, uint64_t{kMaxTextureSize} << 32 | kMaxTextureSize, 8);   // 341 MiB that are not there
    broken("depth", "kind", 28, 1, 4);
    broken("layers", "kind", 32, 1u << 30, 4);
    broken("faces", "kind", 36, 6, 4);
    broken("levels", "levels", 40, 0xffffffff, 4);
    broken("no levels", "levels", 40, 0, 4);
    broken("supercompression", "kind", 44, 2, 4);
    broken("notes outside", "notes", 56, 0xfffffff0, 4);
    broken("notes too long", "notes", 60, 0xffffffff, 4);
    broken("level outside", "outside", 80, good.size(), 8);
    broken("level offset that wraps", "outside", 80, UINT64_MAX - 7, 8);
    broken("level size", "wrong size", 88, UINT64_MAX, 8);
    broken("one wrong bit", "checksum", good.size() - 100, good[good.size() - 100] ^ 1u, 1);
    for (size_t size = 0; size < good.size(); size += size < 400 ? 1 : 97) {
        CHECK(!ktx2_read({good.data(), size}, out).empty());
    }
    // Anything at all: must neither crash nor be taken for a texture that
    // would not fit its own description.
    std::mt19937 random(11);
    for (int round = 0; round < 20'000; ++round) {
        std::vector<uint8_t> file(good.begin(), good.begin() + 600);
        for (int i = 0; i < 4; ++i) file[random() % file.size()] = static_cast<uint8_t>(random());
        if (ktx2_read(file, out).empty()) CHECK(texture_image_problem(out).empty());
    }

    // The same through the folder.
    const std::filesystem::path folder = scratch / "cache";
    std::filesystem::remove_all(folder);
    CHECK(!texture_cache_load(folder, "a", out));
    texture_cache_store(folder, "a", image);
    CHECK(texture_cache_load(folder, "a", out) && same(image, out));
    std::filesystem::resize_file(folder / "a.ktx2", good.size() / 2);
    CHECK(!texture_cache_load(folder, "a", out));
    texture_cache_store(folder, "a", image);                                   // replaced
    CHECK(texture_cache_load(folder, "a", out) && same(image, out));
    size_t files = 0;
    for ([[maybe_unused]] const auto& entry : std::filesystem::directory_iterator(folder)) ++files;
    CHECK(files == 1);                                                         // nothing half-written left
    // A folder that cannot be made: a warning, no more.
    std::ofstream(scratch / "a_file") << "x";
    texture_cache_store(scratch / "a_file" / "cache", "a", image);
    CHECK(!texture_cache_load(scratch / "a_file" / "cache", "a", out));

    TextureImage bad = image;
    bad.levels[1].offset += 16;
    bad.levels.back().offset = SIZE_MAX - 8;
    expect("level past the end", texture_image_problem(bad), "level");
    bad = image;
    bad.levels[2].width += 1;
    expect("level size", texture_image_problem(bad), "wrong size");
    bad = image;
    bad.levels.push_back({1, 1, 0, 16});
    expect("too many levels", texture_image_problem(bad), "more mip levels");
    bad = image;
    bad.bytes.pop_back();
    expect("short data", texture_image_problem(bad), "past the data");
    expect("empty", texture_image_problem({}), "without contents");
}

// A model loaded twice: the second time from the cache, with the same result.
void model_through_cache(const std::filesystem::path& scratch)
{
    const std::filesystem::path file = std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf";
    const PictureSettings settings = {.bake = true, .cache = scratch / "model_cache"};
    std::filesystem::remove_all(settings.cache);
    ModelData raw, first, second;
    CHECK(model_load(file, raw) && model_load(file, first, settings) && model_load(file, second, settings));
    CHECK(raw.textures.size() == first.textures.size() && first.textures.size() == second.textures.size());
    for (size_t i = 0; i < raw.textures.size(); ++i) {
        const TextureData &r = raw.textures[i], &a = first.textures[i], &b = second.textures[i];
        CHECK(r.width == a.width && r.height == a.height && a.width == b.width && a.height == b.height);
        CHECK(a.rgba.empty() && texture_image_problem(a.baked).empty() && same(a.baked, b.baked));
    }
    // Damage every file; the model must load all the same.
    for (const auto& entry : std::filesystem::directory_iterator(settings.cache)) std::filesystem::resize_file(entry.path(), 90);
    ModelData third;
    CHECK(model_load(file, third, settings));
    for (size_t i = 0; i < third.textures.size(); ++i) CHECK(same(third.textures[i].baked, first.textures[i].baked));
}

// Somebody waits: the model comes with its textures as they are, and they are compressed behind it.
// In the cache lies the same as if nobody had been in a hurry.
void compressed_later(const std::filesystem::path& scratch)
{
    const std::filesystem::path file = std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "showcase" / "showcase.gltf";
    PictureSettings settings = {.bake = true, .cache = scratch / "patient_cache"};
    ModelData patient, quick, after;
    CHECK(model_load(file, patient, settings) && patient.uncompressed.empty());
    settings.cache = scratch / "quick_cache";
    settings.impatient = true;
    std::filesystem::remove_all(settings.cache);
    std::filesystem::create_directories(settings.cache);
    CHECK(model_load(file, quick, settings) && quick.textures.size() == patient.textures.size());
    size_t compressed = 0;
    for (const TextureData& t : patient.textures) compressed += t.baked.format != TextureFormat::Rgba8;
    CHECK(compressed > 10 && quick.uncompressed.size() == compressed);
    std::vector<TextureFinisher::Texture> work;
    for (const UncompressedTexture& t : quick.uncompressed) {
        const TextureImage& plain = quick.textures[t.number].baked;
        CHECK(plain.format == TextureFormat::Rgba8 && t.format == patient.textures[t.number].baked.format && texture_image_problem(plain).empty());
        work.push_back({plain, t.format, t.key});
    }
    {
        TextureFinisher none;       // whoever closes at once waits for nothing, and leaves nothing half done
        none.start(work, settings.cache);
    }
    for (const auto& entry : std::filesystem::directory_iterator(settings.cache)) CHECK(entry.path().extension() == ".ktx2");
    TextureFinisher finisher;
    finisher.start(work, settings.cache);
    finisher.wait();
    CHECK(finisher.finished() == compressed);
    CHECK(model_load(file, after, settings) && after.uncompressed.empty());
    for (size_t i = 0; i < after.textures.size(); ++i) CHECK(same(after.textures[i].baked, patient.textures[i].baked));

    // Only the coarse levels, for whoever fetches the others while one walks (texture_stream.h). If all together take little, the rest is read at once, and nobody notices.
    settings.impatient = false;
    settings.coarse = 64;
    ModelData coarse;
    CHECK(model_load(file, coarse, settings) && coarse.uncompressed.empty());
    size_t small = 0;
    uint64_t whole = 0;
    for (size_t i = 0; i < coarse.textures.size(); ++i) {
        const TextureData &t = coarse.textures[i], &all = patient.textures[i];
        whole += all.baked.bytes.size();
        CHECK(t.width == all.width && t.height == all.height && !t.cached.empty() && same(t.baked, from_level(all.baked, t.coarse)));
        CHECK((t.role.uses & kUseMask) ? t.coarse == 0 : std::max(t.baked.levels[0].width, t.baked.levels[0].height) <= 64);
        small += t.coarse > 0;
    }
    CHECK(small > 20 && textures_as_a_whole(coarse) == whole);
    CHECK(textures_load_rest(coarse, settings.cache));
    for (size_t i = 0; i < coarse.textures.size(); ++i) CHECK(coarse.textures[i].coarse == 0 && same(coarse.textures[i].baked, patient.textures[i].baked));
    // A file that is gone meanwhile: that one stays as it is.
    CHECK(model_load(file, coarse, settings));
    std::filesystem::remove(settings.cache / (coarse.textures[0].cached + ".ktx2"));
    CHECK(!textures_load_rest(coarse, settings.cache) && coarse.textures[0].coarse > 0 && coarse.textures[3].coarse == 0);
}

// Every piece once, and an exception reaches the caller.
void shared_work()
{
    std::vector<std::atomic<int>> done(1000);
    share_work(1000, 8, [&](uint32_t i) { ++done[i]; });
    CHECK(std::all_of(done.begin(), done.end(), [](const auto& n) { return n == 1; }));
    bool caught = false;
    try {
        share_work(1000, 8, [](uint32_t i) { if (i % 100 == 7) throw std::runtime_error("no"); });
    } catch (const std::runtime_error&) {
        caught = true;
    }
    CHECK(caught);
    share_work(0, 8, [](uint32_t) { CHECK(false); });
}

// ---- The plan for the upload ---------------------------------------------------------

void uploads()
{
    std::mt19937 random(3);
    size_t split = 0;
    for (int round = 0; round < 3000; ++round) {
        StagingCursor cursor = {.segment_size = 16ull * (64 + random() % 1000)};
        for (int k = 0; k < 4; ++k) {
            const StagingCursor before = cursor;
            std::string problem;
            if (random() % 2) {
                const uint64_t size = 4 * (1 + random() % 9000);
                const std::vector<UploadCopy> copies = plan_buffer_upload(size, cursor);
                split += copies.size() > 1;
                problem = upload_problem(copies, nullptr, size, before);
            } else {
                const TextureFormat format = TextureFormat(random() % 4);
                const TextureImage image = texture_image_layout(format, false, 1 + random() % 200, 1 + random() % 90);
                const std::vector<UploadCopy> copies = plan_texture_upload(image, cursor);
                split += copies.size() > image.levels.size();
                problem = upload_problem(copies, &image, image.bytes.size(), before);
            }
            if (!problem.empty()) {
                std::printf("FAIL upload plan %d: %s\n", round, problem.c_str());
                ++g_failures;
                return;
            }
            CHECK(cursor.used <= cursor.segment_size);
        }
    }
    CHECK(split > 100);

    // Damaged plans are noticed.
    const TextureImage image = texture_image_layout(TextureFormat::Bc7, false, 50, 50);
    const StagingCursor start = {.segment_size = 1024, .used = 100};
    StagingCursor cursor = start;
    const std::vector<UploadCopy> good = plan_texture_upload(image, cursor);
    CHECK(upload_problem(good, &image, image.bytes.size(), start).empty() && good.size() > 6);
    const auto broken = [&](const char* what, const char* want, const std::function<void(std::vector<UploadCopy>&)>& damage) {
        std::vector<UploadCopy> copies = good;
        damage(copies);
        expect(what, upload_problem(copies, &image, image.bytes.size(), start), want);
    };
    using C = std::vector<UploadCopy>;
    broken("one missing", "gap", [](C& c) { c.erase(c.begin() + 1); });
    broken("last missing", "missing", [](C& c) { c.pop_back(); });
    broken("out of its segment", "outside its segment", [](C& c) { c[0].staging = 1024 - 16; });
    broken("staging that wraps", "outside its segment", [](C& c) { c[0].staging = UINT64_MAX - 15; });
    broken("staging reused too early", "in use", [](C& c) { c[1].next_segment = false; c[1].staging = 112; });
    broken("misaligned", "misaligned", [](C& c) { c[0].staging += 4; });
    broken("source", "reads past", [](C& c) { c[0].source = UINT64_MAX; });
    broken("wrong source", "belong elsewhere", [](C& c) { c[1].source += 16; });
    broken("too high", "outside its mip", [](C& c) { c[0].height = 100; });
    broken("half a block", "blocks", [](C& c) { c[0].height -= 1; });
    broken("too wide", "outside its mip", [](C& c) { c[0].width += 4; });
    broken("a level that is not there", "gap", [](C& c) { c[0].level = 40; });
    StagingCursor tiny = {.segment_size = 64};
    expect("a segment smaller than a row", upload_problem(plan_texture_upload(image, tiny), &image, image.bytes.size(), {.segment_size = 64}), "missing");
    tiny = {.segment_size = 0};
    expect("no memory", upload_problem(plan_buffer_upload(64, tiny), nullptr, 64, {}), "no staging");
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    std::filesystem::create_directories(argv[1]);
    levels();
    compression();
    damaged_files(argv[1]);
    short_reads(argv[1]);
    model_through_cache(argv[1]);
    compressed_later(argv[1]);
    shared_work();
    uploads();
    if (g_failures == 0) std::printf("all texture tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
