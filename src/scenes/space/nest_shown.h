// What goes on in the raiders' nest Shrike: their ships on the decks, lamps in the caves, a reactor that flickers, sunlight that falls in through a shaft. Whatever stands still of it is in
// assets/models/space/nest.gltf, written by tools/space/nest.py, whose numbers are repeated here; test_space asks whether they still meet the thing. In the nest's own space, its throat towards +Z.
#pragma once

#include <glm/glm.hpp>

#include <array>

struct Parked {
    glm::vec3 at;
    float turned;               // radians, about the vertical
    bool heavy;
};
// `nest.py --places` prints them. Whoever has flown out does not stand there any more.
constexpr std::array<Parked, 5> kNestParks = {{{{66, -55, 24}, 0.40f, false}, {{20, 41, -118}, 2.20f, false}, {{-150, 33, 40}, -0.90f, false}, {{-20, -93, 60}, 1.30f, false}, {{90, 24.2f, -60}, 0, true}}};
constexpr glm::vec3 kNestHeart = {-190, -60, -110}, kNestSun = {0.514f, 0.266f, 0.813f};
// Before the lamps on the walls of the throat, as `nest.py --places` prints them; and in the middle of caves where crystals are.
constexpr std::array<glm::vec3, 24> kNestThroat = {{{88, -97, 601}, {5, -41, 628}, {68, -92, 580}, {-2, -39, 602}, {73, -94, 549}, {-24, -32, 578}, {54, -91, 510}, {31, -78, 480}, {-40, -30, 517}, {25, -81, 445}, {-52,
                                                   -25, 469}, {8, -69, 418}, {-55, -27, 441}, {17, -70, 397}, {-68, -21, 402}, {22, -72, 375}, {-64, -12, 362}, {30, -69, 352}, {-46, -17, 326}, {40, -65, 318}, {-38, -0,
                                                   271}, {50, -57, 251}, {-27, -3, 253}, {-37, 3, 221}}};
constexpr std::array<glm::vec3, 5> kNestGlows = {{{280, -550, 215}, {345, -325, 25}, {470, -230, -120}, {270, 530, -245}, {-560, 100, -250}}};
