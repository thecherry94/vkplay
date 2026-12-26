// Compressed textures on disk, so that a model's pictures are unpacked and
// compressed only once. A file's name says what it was made of (a hash of
// the picture file and of everything that decides what becomes of it), so
// nothing ever has to be compared or updated.
//
// The files are KTX2, the Khronos container for GPU textures: other tools
// can open them, and the format number in it is Vulkan's own.
#pragma once

#include "base/texture_image.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

// Not a cryptographic hash. Whoever can write to the cache folder could
// put another picture there anyway.
uint64_t hash_bytes(std::span<const uint8_t> bytes, uint64_t seed);

std::vector<uint8_t> ktx2_write(const TextureImage& image);

// Reads what ktx2_write wrote, and trusts none of it: a file may be cut off,
// damaged or made to do harm. Returns why it cannot be used; empty = fine.
std::string ktx2_read(std::span<const uint8_t> file, TextureImage& out);

// The coarse levels lie at the beginning of a file, so whoever wants only those reads only its beginning (texture_stream.h). Each level has a checksum of its own.
// `out` gets the levels from `part.first` on, its largest one is level `first`. `needed`: so many bytes of the file it takes. If `file` holds fewer, that is
// all one learns: `out` stays empty, and there is no complaint. Files from before there were such sums say kNoLevelSums.
struct CachedPart {
    uint32_t first = 0;
    uint32_t side = 0;                      // if not 0: `first` is to be the first level that is no wider and no higher than that
    uint32_t width = 0, height = 0;         // found out: of the whole texture
};
std::string ktx2_read_from(std::span<const uint8_t> file, CachedPart& part, TextureImage& out, size_t& needed);
constexpr char kNoLevelSums[] = "it has no checksums for single levels";

// Both quiet when there is no such file. A damaged one is reported and
// treated as if it were not there; one that cannot be written, too.
bool texture_cache_load(const std::filesystem::path& folder, const std::string& key, TextureImage& out);
// The same for a part of it, reading no more than that. A file without sums for single levels is read whole, once, and written anew with them.
bool texture_cache_load_from(const std::filesystem::path& folder, const std::string& key, CachedPart& part, TextureImage& out);
void texture_cache_store(const std::filesystem::path& folder, const std::string& key, const TextureImage& image);
