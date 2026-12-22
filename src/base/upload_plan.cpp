#include "base/upload_plan.h"

#include <algorithm>
#include <format>

namespace {

// Room in the current segment, or all of the next one when less than `least`
// is left.
uint64_t make_room(StagingCursor& cursor, uint64_t least, bool& next_segment)
{
    cursor.used = (cursor.used + kStagingAlignment - 1) / kStagingAlignment * kStagingAlignment;
    next_segment = cursor.used + least > cursor.segment_size;
    if (next_segment) cursor.used = 0;
    return cursor.segment_size - cursor.used;
}

}   // namespace

std::vector<UploadCopy> plan_buffer_upload(uint64_t size, StagingCursor& cursor)
{
    std::vector<UploadCopy> copies;
    for (uint64_t done = 0; done < size;) {
        UploadCopy copy;
        const uint64_t room = make_room(cursor, kStagingAlignment, copy.next_segment);
        copy.staging = cursor.used;
        copy.source = done;
        copy.size = std::min(size - done, room / 4 * 4);
        if (copy.size == 0) return {};       // hardly any memory: upload_problem will say so
        cursor.used += copy.size;
        done += copy.size;
        copies.push_back(copy);
    }
    return copies;
}

// book-begin: texture-plan
// Whole rows of blocks, as many as fit. A texture may be larger than a
// segment; a row of blocks never is (64 KiB for the widest texture).
std::vector<UploadCopy> plan_texture_upload(const TextureImage& image, StagingCursor& cursor)
{
    const BlockSize block = block_size(image.format);
    std::vector<UploadCopy> copies;
    for (uint32_t i = 0; i < image.levels.size(); ++i) {
        const TextureLevel& level = image.levels[i];
        const uint32_t rows = (level.height + block.edge - 1) / block.edge;
        const uint64_t row_bytes = level.size / rows;
        for (uint32_t row = 0; row < rows;) {
            UploadCopy copy = {.level = i, .y = row * block.edge, .width = level.width};
            const uint64_t room = make_room(cursor, row_bytes, copy.next_segment);
            const uint32_t count = static_cast<uint32_t>(std::min<uint64_t>(rows - row, room / row_bytes));
            if (count == 0) return {};   // a segment smaller than a row: upload_problem will say so
            copy.staging = cursor.used;
            copy.source = level.offset + row * row_bytes;
            copy.size = count * row_bytes;
            // Blocks at the lower edge may stick out; the copy may not.
            copy.height = std::min(count * block.edge, level.height - copy.y);
            cursor.used += copy.size;
            row += count;
            copies.push_back(copy);
        }
    }
    return copies;
}
// book-end: texture-plan

std::string upload_problem(const std::vector<UploadCopy>& copies, const TextureImage* image, uint64_t size, StagingCursor before)
{
    if (before.segment_size == 0 || before.used > before.segment_size) return "no staging memory";
    uint64_t taken = before.used, arrived = 0;
    uint32_t level = 0, y = 0;           // where a texture should go on
    for (size_t i = 0; i < copies.size(); ++i) {
        const UploadCopy& copy = copies[i];
        const auto bad = [&](const char* what) { return std::format("copy {}: {}", i, what); };
        if (copy.next_segment) taken = 0;
        if (copy.size == 0) return bad("empty");
        if (copy.staging % kStagingAlignment != 0) return bad("misaligned");
        if (copy.staging < taken) return bad("overwrites staging memory in use");
        if (copy.staging > before.segment_size || copy.size > before.segment_size - copy.staging) return bad("outside its segment");
        taken = copy.staging + copy.size;
        if (copy.source > size || copy.size > size - copy.source) return bad("reads past the data");
        if (!image) {
            if (copy.source != arrived || copy.source % 4 != 0) return bad("leaves a gap or an overlap");
        } else {
            const uint32_t edge = block_size(image->format).edge;
            if (copy.level != level || copy.y != y || level >= image->levels.size()) return bad("leaves a gap or an overlap");
            const TextureLevel& to = image->levels[level];
            if (copy.width != to.width || copy.height == 0 || copy.height > to.height - copy.y) return bad("outside its mip level");
            if (copy.y % edge != 0 || (copy.height % edge != 0 && copy.y + copy.height != to.height)) return bad("cuts through blocks");
            const uint64_t row_bytes = level_bytes(image->format, to.width, 1);
            if (copy.source != to.offset + copy.y / edge * row_bytes ||
                copy.size != (copy.height + edge - 1) / edge * row_bytes) {
                return bad("bytes that belong elsewhere");
            }
            y += copy.height;
            if (y == to.height) {
                ++level;
                y = 0;
            }
        }
        arrived += copy.size;
    }
    const bool complete = image ? level == image->levels.size() : arrived == size;
    return complete ? "" : "something is missing";
}
