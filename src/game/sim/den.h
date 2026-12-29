// Where everything is in a raiders' nest: a text beside the shape of its rock, assets/game/places/<file>.den, written by whatever built the rock (tools/space/nest.py). Neither the rules nor
// the picture know any place of a nest by themselves, so another one is another pair of files. There is more of everything than one visit needs: which of it is used is thrown anew (nest.h).
//
// One thing in each line, in metres and in the nest's own space, comments behind a #:
//     mouth  x y z  out     a cave by which they fly out, and which way that is
//     core   x y z          where the reactor may hang
//     turret x y z  out     where a turret may stand, and the way from the wall
//     dish   x y z  out     where the dish may stand by which they call for help
//     stores x y z          what they have taken
//     park   x y z  turned light|heavy        a deck for a ship
//     lamp, glow, bar  x y z                  what shines and sounds: lamps on walls, crystals, where music plays
//     goes, cargo      x y z  x y z           who floats from here to there and back, in a suit or with goods
//     sun    x y z                            the way to the sun, through the shaft
#pragma once

#include <glm/glm.hpp>

#include <string>
#include <string_view>
#include <vector>

struct Den {
    struct Spot {
        glm::dvec3 at = {}, out = {0, 1, 0};
    };
    struct Park {
        glm::dvec3 at = {};
        float turned = 0;                   // radians, about the vertical
        bool heavy = false;
    };
    struct Walk {
        glm::dvec3 from = {}, to = {};
    };
    std::vector<Spot> mouths, turrets, dishes;
    std::vector<glm::dvec3> cores, lamps, glows, bars;
    std::vector<Park> parks;
    std::vector<Walk> goes, cargo;
    glm::dvec3 stores = {}, sun = {0, 0, 1};
};

// What is wrong with it and in which line, or nothing; `out` changes only if all is well. Nothing in it is believed.
std::string den_read(std::string_view text, Den& out);
