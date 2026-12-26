// A picture of ground that repeats, painted like the ground itself came about: first the soil, then what has fallen on it, one thing after the other. Each pixel
// knows its colour and how high it lies, so that whatever comes later covers what was there.
#pragma once

#include "land.h"

#include "../paint.h"

#include <functional>
#include <utility>
#include <vector>

namespace land {

struct Canvas {
    int w, h;
    float pixel;                            // metres
    std::vector<float> high;                // metres
    std::vector<vec3> color;

    // `soil` is asked for each pixel, by many threads at once: (metres from the left, metres from the top) -> how high, which colour.
    Canvas(int width, int height, float metres_wide, const std::function<std::pair<float, vec3>(vec2)>& soil);
    vec2 size() const { return pixel * vec2(w, h); }
    float height_at(vec2 at) const { return high[index(static_cast<int>(std::floor(at.x / pixel)), static_cast<int>(std::floor(at.y / pixel)))]; }
    size_t index(int x, int y) const { return static_cast<size_t>((y % h + h) % h) * static_cast<size_t>(w) + static_cast<size_t>((x % w + w) % w); }
    // f(metres from `at`, how high, which colour) for all pixels up to `reach` away. Over the edge it goes on at the other side.
    template <typename F> void around(vec2 at, float reach, const F& f)
    {
        const int x0 = static_cast<int>(std::floor((at.x - reach) / pixel)), x1 = static_cast<int>(std::floor((at.x + reach) / pixel));
        const int y0 = static_cast<int>(std::floor((at.y - reach) / pixel)), y1 = static_cast<int>(std::floor((at.y + reach) / pixel));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const size_t i = index(x, y);
                f((vec2(x, y) + 0.5f) * pixel - at, high[i], color[i]);
            }
        }
    }
    // A stone with corners, or a round one: `size` its diameter, `out` how much of it looks out of the ground, `dust` how much soil lies on it.
    void stone(vec2 at, float size, float out, float dust, bool round, vec3 of, Rng& rng);
    void clod(vec2 at, float size, float out, vec3 of, Rng& rng);
    // A stalk or blade that has fallen down, bent a little. `lit`: the colour of its end, seen from its root.
    void straw(vec2 from, float angle, float length, float wide, vec3 of, vec3 lit, Rng& rng);
    // A leaf with a stalk at `from`, `wide` at its widest.
    void leaf(vec2 from, float angle, float length, float wide, vec3 of, Rng& rng);

    // Writes <name>.jpg and <name>_n.jpg. What lies deeper than its surroundings gets darker.
    void write(const char* name, float dark = 0.5f) const;
};

// A point strewn into each cell of a grid that repeats: for mud that has burst, and for crumbs.
struct Strewn {
    int across, down;
    std::vector<vec3> points;               // where in its cell, and a number from 0 to 1 that belongs to it
    Strewn(int cells_across, int cells_down, uint64_t seed);
    // To the three nearest points, in cells, the numbers of the first two, and the ways to them.
    struct Nearest { float first, second, third, number, other; vec2 to_first, to_second; };
    // How far it is from there to the line between the two nearest, if the whole picture is one metre wide and high. Cells may be long and narrow; the line is as wide everywhere.
    float to_border(const Nearest& n) const;
    Nearest nearest(vec2 uv) const;
    // Grains of different sizes heaped onto each other: how high the topmost one is, about 0 to 1.
    float grains(vec2 uv) const;
};

// floors.cpp
void track_floor();
void soil_floor();                          // under grass
void field_floor();                         // between rows of corn
void cut_floor();                           // of a meadow after the mower
void pebble_faces();
void road_floor();                          // road.cpp
void gravel_floor();                        // around a town

}   // namespace land
