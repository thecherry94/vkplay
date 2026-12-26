// The relief of clothes: a normal map on a pattern of flat pieces, as a tailor lays them out. Made by others, so it is asked first whether it is right.
// Then the heights are worked out whose slopes it shows.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

struct Pattern {
    uint32_t side = 0;                       // of the picture, in pixels
    uint32_t pieces = 0;
    std::vector<uint32_t> of_corner;         // for each corner of the mesh the piece it belongs to
    std::vector<uint16_t> of_pixel;          // the same, counted from 1; 0: no cloth lies there
    float metre = 0;                         // how much cloth a pixel is wide
};
// Pieces are what hangs together by its corners. Whoever makes a model cuts it in two wherever its picture has a seam.
Pattern pattern_of(std::span<const glm::vec3> places, std::span<const glm::vec2> uvs, std::span<const uint32_t> indices, uint32_t side);

// For each piece: are its folds the slopes of any height at all? 1: yes. -1: they would be if up and down were exchanged. Around 0: nobody can tell.
// `relief`: RGBA, 8 bits, `side` by `side`, green is up.
std::vector<float> upright(const Pattern& pattern, std::span<const uint8_t> relief);
constexpr float kUpsideDown = -0.3f;         // below this somebody has exchanged them
// Exchanges them in such pieces. Only in what is wider than a centimetre: seams and buttons were drawn by somebody else, and are right.
void put_upright(const Pattern& pattern, const std::vector<float>& how_upright, std::vector<uint8_t>& relief);

// For each pixel how far the cloth stands out there, in metres; 0 on average over a hand's width, and at the rim of each piece.
std::vector<float> heights(const Pattern& pattern, std::span<const uint8_t> relief);
