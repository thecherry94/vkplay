#include "base/free_ground.h"

#include "base/image_io.h"

#include <cmath>

static uint8_t square_at(const FreeGround& map, glm::vec3 at)
{
    const glm::vec2 place = (glm::vec2(at.x, at.z) - map.corner) / map.square;
    if (!(place.x >= 0 && place.y >= 0 && place.x < static_cast<float>(map.width) && place.y < static_cast<float>(map.depth))) return 0;
    return map.what[static_cast<size_t>(place.y) * static_cast<size_t>(map.width) + static_cast<size_t>(place.x)];
}

bool free_ground(const FreeGround& map, glm::vec3 at) { return square_at(map, at) != 0; }

float free_ground_height(const FreeGround& map, glm::vec3 at, float otherwise)
{
    const uint8_t what = square_at(map, at);
    return what ? 0.01f * static_cast<float>(what - kGroundZero) : otherwise;
}

bool free_ground_read(const std::filesystem::path& picture, glm::vec2 corner, float square, FreeGround& out)
{
    uint32_t width = 0, depth = 0;
    std::vector<uint8_t> rgba;
    if (!read_image(picture, width, depth, rgba) || width > 16384 || depth > 16384 || !(square >= 0.01f && square <= 10)) return false;
    FreeGround map{.corner = corner, .square = square, .width = static_cast<int>(width), .depth = static_cast<int>(depth), .what = {}};
    for (size_t i = 0; i < static_cast<size_t>(width) * depth; ++i) map.what.push_back(rgba[4 * i]);
    out = std::move(map);
    return true;
}

bool free_ground_write(const std::filesystem::path& picture, const FreeGround& map)
{
    std::vector<uint8_t> rgba;
    for (const uint8_t w : map.what) rgba.insert(rgba.end(), {w, w, w, 255});
    return write_png(picture, static_cast<uint32_t>(map.width), static_cast<uint32_t>(map.depth), rgba.data());
}
