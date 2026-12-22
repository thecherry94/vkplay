// Cutting data into copies that go through a small piece of memory. The part
// of base/upload.h that needs no GPU, so that tests can check every copy.
#pragma once

#include "base/texture_image.h"

#include <cstdint>
#include <string>
#include <vector>

// Where the next copy goes in the staging memory: `segments` equal pieces
// that are filled one after the other.
struct StagingCursor {
    uint64_t segment_size = 0;
    uint64_t used = 0;                   // of the current segment
};

// One copy. Its source has already been placed in the staging memory.
struct UploadCopy {
    bool next_segment = false;           // the current one is full: submit it and go on in the next
    uint64_t staging = 0;                // place within the segment
    uint64_t source = 0, size = 0;       // bytes of the data
    // Buffers: `source` is also the place in the buffer. Textures:
    uint32_t level = 0;
    uint32_t y = 0, width = 0, height = 0;   // texels; always from x = 0
};

// Enough for every rule of Vulkan about where a copy may start: a multiple
// of 4 and of the size of a block.
constexpr uint64_t kStagingAlignment = 16;

std::vector<UploadCopy> plan_buffer_upload(uint64_t size, StagingCursor& cursor);
std::vector<UploadCopy> plan_texture_upload(const TextureImage& image, StagingCursor& cursor);

// Says why these copies must not be made; empty = nothing found. Every byte
// has to arrive, once, from inside its segment, and no two copies may use the
// same staging memory before the segment is submitted.
std::string upload_problem(const std::vector<UploadCopy>& copies, const TextureImage* image, uint64_t size,
                           StagingCursor before);
