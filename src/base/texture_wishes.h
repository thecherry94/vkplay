// How fine each texture has to be, seen from one place, and what to do about it. No GPU and no files involved: plain numbers in, plain
// numbers out, so that the same way through a scene asks for the same textures every time. Who fetches them: texture_stream.h.
//
// A texture is a chain of levels, each half as wide as the one before. Something at 100 metres needs the coarse ones only. How coarse follows from
// how far away it is and how densely the picture lies on it, and both are known without asking the graphics card. Only the distance counts and
// never the direction: rays go behind the camera as well, and in a flat mirror nothing looks larger than it would directly.
#pragma once

#include "base/model_data.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// book-begin: spots
// Somewhere in this box lies this texture, `density` times on a metre where it lies most loosely: there one needs the finest level.
struct TextureSpot {
    glm::vec3 min = {}, max = {};
    uint32_t texture = 0;
    float density = 0;
};
struct TextureSpots {
    std::vector<TextureSpot> rest;         // of things that stay where they are, those close together in one
    std::vector<TextureSpot> moving;       // one for each texture of each part that can move; the boxes as they were loaded
    std::vector<uint32_t> part;            // of `moving`: the number of the part, counted from the first instance that moves
};
// book-end: spots
constexpr float kSpotsApart = 8;            // metres: things of the same texture in a cube of this size count as one
TextureSpots texture_spots(const ModelData& data);

struct TextureViewer {
    glm::vec3 from = {}, to = {};          // where the camera is, and where it will be when what is wanted now has arrived
    float pixels = 1000;                   // of the finished picture for a metre at one metre
    glm::vec3 ahead = {};                  // which way the camera looks, 0: nobody knows. It only decides what comes first
};
constexpr float kClosest = 0.3f;            // metres: nobody gets closer to anything
// The coarsest level of each texture that is still as fine as the picture; kNoWish: nobody wears it. sizes: width times height of level 0, the square root of it.
constexpr uint8_t kNoWish = 255;
// moved: where each part that can move is now, by its number (TextureSpots::part); empty: where it was loaded.
struct MovedBox {
    glm::vec3 min = {}, max = {};
};
constexpr float kMayWalk = 2;               // metres that somebody gets away from there before what is fetched now has arrived
std::vector<uint8_t> texture_wishes(const TextureSpots& spots, std::span<const float> sizes, const TextureViewer& viewer, std::span<const MovedBox> moved = {},
                                    std::vector<float>* fills = nullptr);
// fills: how much of the picture each texture fills, roughly: 1 for a square as wide as it is far away.
constexpr float kFillsAll = 4;

// book-begin: texture-state
// What there is of one texture, and what each level weighs.
struct TextureLevels {
    std::vector<uint32_t> bytes;           // of each level, the finest first
    uint8_t tail = 0;                      // from this level on it is always there
    uint8_t there = 0;                     // the finest level that is there now
    uint8_t coming = 0;                    // and will be, once what is on its way has arrived; the same if nothing is
    bool whole = false;                    // always all of it: a picture with holes in it, which rays read at its finest
    bool fixed = false;                    // nobody can exchange it: it counts, and stays as it is
    bool renew = false;                    // what is there was shown in a hurry, uncompressed. It is to be exchanged even for the same level
    bool renewing = false;                 // and that is on its way
    float idle = 0;                        // seconds for which it has been finer than anybody needs
};
struct TextureOrder {
    uint32_t texture = 0;
    uint8_t first = 0;                     // from this level on
    bool operator==(const TextureOrder&) const = default;
};
struct TexturePlan {
    std::vector<TextureOrder> fetch;       // the most urgent first
    std::vector<TextureOrder> drop;        // is finer than needed, or has to make room
    uint8_t coarser = 0;                   // so many levels were taken off all wishes, because they do not fit
};
// book-end: texture-state
uint64_t bytes_from(const TextureLevels& levels, uint8_t first);
inline bool on_its_way(const TextureLevels& x) { return x.coming != x.there || x.renewing; }

constexpr float kIdleSeconds = 4;           // whoever turns back at once finds everything as it was
constexpr uint8_t kLevelsAtOnce = 2;         // finer in one go: first something of everything, then the finest of anything. The way there costs a sixteenth more to read
constexpr size_t kMostOnTheirWay = 16;      // textures that are fetched at the same time
// memory: bytes that all textures together may take, with what is on its way; it is never exceeded, unless not even the tails fit. Then only tails are wanted.
// fills: as from texture_wishes; what fills the picture comes first. Empty: all are alike.
TexturePlan texture_plan(std::span<const TextureLevels> textures, std::span<const uint8_t> wishes, uint64_t memory, std::span<const float> fills = {});
