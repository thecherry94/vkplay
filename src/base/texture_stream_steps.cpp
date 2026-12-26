#include "base/texture_stream_steps.h"

#include <algorithm>

bool texture_exchange_step(TextureExchange& e, size_t space, size_t& used, std::vector<TextureCopy>& copies)
{
    const TextureImage& image = e.data;
    if (!e.begun) e.level = static_cast<uint32_t>(image.levels.size()) - 1, e.row = 0, e.begun = true;
    const BlockSize block = block_size(image.format);
    while (true) {
        const TextureLevel& level = image.levels[e.level];
        const uint32_t rows = (level.height + block.edge - 1) / block.edge;
        const size_t row = size_t{(level.width + block.edge - 1) / block.edge} * block.bytes;
        used = (used + 15) / 16 * 16;                       // where a copy may begin, for every format
        const uint32_t fit = used < space ? static_cast<uint32_t>(std::min<size_t>((space - used) / row, rows - e.row)) : 0;
        if (fit == 0) {
            used = std::min(used, space);
            return false;
        }
        const uint32_t y = e.row * block.edge;
        copies.push_back({e.level, y, level.width, std::min(fit * block.edge, level.height - y), level.offset + e.row * row, fit * row, used});
        used += fit * row;
        e.row += fit;
        if (e.row < rows) return false;
        if (e.level == 0) return true;
        --e.level, e.row = 0;
    }
}
