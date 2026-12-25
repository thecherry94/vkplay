// Cloth that falls, folds and lies on a body that moves, for the programs that
// make our scenes. It is worked out once, when the scene is made; the renderer
// only sees joints (cloth_joints.h).
//
// Points with a weight, held together along the edges of triangles. Extended
// position based dynamics (Macklin, Müller and Chentanez 2016) with many small
// steps instead of many repetitions in one (Macklin and others 2019).
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// As the tailor cut it: its edges want to be as long as here, and flat.
struct ClothCut {
    std::vector<glm::vec3> points;
    std::vector<glm::uvec3> triangles;
    std::vector<glm::mat3> looser;     // of each point, how much larger the cloth is than it lies there: lengths are measured after this; empty: not at all
    std::vector<float> layers;         // of each point, how many times stiffer the cloth is there, where it lies double; empty: 1
};

// What it lies on: rods with round ends, thicker at one end than at the other.
struct Rod {
    glm::vec3 a, b;
    float radius_a, radius_b;
};

struct ClothStuff {
    float weight = 0.35f;              // kg per square metre
    float stiffness = 1.0e-4f;         // against bending, in newton metres: 1e-5 a shirt, 1e-4 a raincoat, 1e-3 thin rubber
    float give = 1.0e-4f;              // how far an edge gives way, metres per newton
    float thick = 0.010f;              // two layers of it keep this far apart, and half of it from the body
    float grip = 0.35f;                // friction on the body and on itself
    float air = 1.2f;                  // what the air weighs, kg per cubic metre; 0: no air
    float calm = 8;                    // friction inside the cloth: how much of what one point moves differently from its
                                       // neighbours is lost in a second (e^-calm is left)
    float yields = 0;                  // bent more than this it stays bent, in 1 / metres of radius: 100 is a radius of 1 cm; 0: it always wants to be flat again. Not where it lies double
    float creased = 1;                 // and where it has been, it bends this many times more easily
    int steps = 40;                    // to a frame
    uint32_t mistake = 0;              // deliberate ones, for the test: stiffness counts twice (321), the body's movement is
                                       // forgotten (322), layers do not feel each other (323), being pushed out gives speed (327),
                                       // creases are forgotten (631), what the tailor added as well (632), leashes do not hold (633),
                                       // what is sewn on does not turn with the body (635)
};

class Cloth {
public:
    Cloth(const ClothCut& cut, const ClothStuff& stuff);
    // Goes on by `seconds`, while the body moves from the first of these poses to the second (the same rods).
    void go_on(const std::vector<Rod>& from, const std::vector<Rod>& to, float seconds);

    const std::vector<glm::vec3>& points() const { return at; }
    // From now on this point goes where the start of that rod goes, and turns with it if the rod is not upright, as if it were sewn to the body.
    void pin(uint32_t point, uint32_t rod) { light[point] = 0, pins.push_back({point, rod}); }
    // This point gets no further than `metres` away from the start of that rod: a cuff that is buttoned at the wrist.
    void leash(uint32_t point, uint32_t rod, float metres) { leashes.push_back({point, rod, metres}); }
    // How much of ClothCut::looser there is already, 0 to 1. Cloth that is too large from one moment to the next crumples like paper;
    // if it grows into its size, and is stiffer until then, it finds a few large folds.
    void loosen(float share) { loose = share; }
    void creases(float yields) { stuff.yields = yields; }        // from now on (ClothStuff::yields)
    float longest_stretch() const;                               // of any edge: 1 = as cut

private:
    struct Edge {
        uint32_t a, b;
        float tight, length;           // as it lay when it was cut, and as long as it is
    };
    // Two triangles with a common edge. The sum of `share` times the four points is 0 where the cloth is flat.
    struct Fold {
        uint32_t p[4];
        float share[4];
        float soft;
        float curves;                  // the length of that sum times this is 1 / radius
        bool single = true;            // it does not lie double here
        float stays = 0;               // how long the sum is where it wants to be, outwards from the front of the cloth
    };
    struct Touch {
        uint32_t point, rod;
    };
    void find_neighbours(const std::vector<Rod>& from, const std::vector<Rod>& to, float reach);

    ClothStuff stuff;
    float loose = 1;
    std::vector<glm::vec3> at, before, speed;
    std::vector<float> light;          // 1 / kg; 0: held
    std::vector<glm::vec3> cut_points;
    std::vector<glm::uvec3> triangles;
    std::vector<Edge> edges;
    std::vector<Fold> folds;
    struct Leash {
        uint32_t point, rod;
        float metres;
    };
    std::vector<Touch> pins;
    std::vector<Leash> leashes;
    std::vector<Touch> touches;        // points and rods that may meet in this frame
    std::vector<std::pair<uint32_t, uint32_t>> pairs;            // points of the cloth that may
};
