// Clear air and what it does to sunlight: why the sky is blue, why the sun
// sets red, how dusk gets dark. Air is two things. Molecules scatter blue
// light most. Haze, fine dust near the ground, scatters light of all colours
// forwards, around the sun. High up, ozone swallows some green and red, which
// is what keeps the sky blue after sunset.
//
// Two small tables hold what is expensive to find out (after Hillaire 2020):
// how much sunlight arrives at a height, and how much light has been
// scattered more than once there. They change only when the air changes. The
// sky for a moment is then one short walk along each ray
// (shaders/air.slang), and what this file needs to know about it for the
// processor, light on the ground and the colour of the sun, is a table too.
//
// Lengths are kilometres. Light is counted in the sun's: 1 is what arrives
// from the sun outside the air. White is the light of a clear noon.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

constexpr double kEarth = 6360, kAirHeight = 100;   // radius and depth of the air
constexpr float kUsualHaze = 0.1f;                  // a clear day in the country is 0.05, a hazy one in a town 0.3

// Air is calculated for three pure colours, not for the red, green and blue of a screen, each
// of which is a wide mixture. air_rgb turns light of the three into those of a screen. The
// three and the matrix are chosen so that the result is the sky one gets with 45 colours
// (tools/sky/colours.py). With 680, 550 and 440 nm taken for red, green and blue, as is
// usual, the sky after sunset has twice the red it should have.
constexpr double kAirWaves[3] = {0.620, 0.530, 0.450};   // micrometres
glm::dvec3 air_rgb(glm::dvec3 light);
const glm::dmat3& air_rgb_matrix();

// What a colour (in micrometres) means for each part of the air.
double molecules_at(double wave);            // scattered per kilometre at sea level
double haze_growth(double wave);             // light lost in haze, compared with 0.55 micrometres
double ozone_layer(double per_molecule);     // swallowed per kilometre in the middle of the layer; m2 per molecule

struct Air {
    // At sea level, per kilometre. Lost: scattered or swallowed.
    glm::dvec3 molecules = {}, haze_scattered = {}, haze_lost = {};
    glm::dvec3 ozone = {};     // at a height of 25 km, where it is thickest
    glm::dvec3 ground = {};    // share of light that fields, woods and roofs throw back
};
// haze: how much of the light coming straight down it takes, as an optical
// depth: 0.1 takes 1 - e^-0.1, a tenth. For green light; blue loses more.
Air air_with_haze(float haze);

// The phase functions: how light that is scattered spreads, per solid angle.
double molecule_phase(double cosine);
double haze_phase(double cosine);

struct AirPoint {
    glm::dvec3 molecules, haze, lost;   // light scattered by each and light lost, per kilometre
};
AirPoint air_at(const Air& air, double height);

constexpr glm::uvec2 kSunlightTable = {256, 64}, kAroundTable = {64, 32};
constexpr uint32_t kMomentTable = 128;

// Light on the ground for one height of the sun, per unit of sunlight, clear sky. For a screen.
struct AirMoment {
    glm::vec3 floor, wall;   // from the sky alone, divided by pi: on a level floor, and the mean of all walls
    glm::vec3 sun;           // the sun's own share, for a surface that faces it
};

struct AirTables {
    Air air;
    std::vector<glm::vec4> sunlight;   // [kSunlightTable] share of the sunlight that arrives: across the sun's
                                       // height in the sky, down the height above ground
    std::vector<glm::vec4> around;     // [kAroundTable] light scattered twice and more, that arrives there
    std::vector<AirMoment> moments;    // [kMomentTable] over the sun's height
};
AirTables air_tables(const Air& air);

// Reading them. sun: sine of its height above the horizon.
glm::dvec3 air_sunlight(const AirTables& tables, double height, double sun);   // 0 behind the Earth
glm::dvec3 air_around(const AirTables& tables, double height, double sun);
AirMoment air_moment(const AirTables& tables, double sun);

// What a ray meets on its way out of the air or down to the ground.
struct AirAlong {
    glm::dvec3 clear = {};     // light towards the eye: from molecules, and all that was scattered more than once
    glm::dvec3 haze = {};      // sunlight scattered once by haze, still to be multiplied by haze_phase
    glm::dvec3 through = {};   // share of the light from the other end that gets here
    bool ground = false;       // it ends on the ground
};
constexpr uint32_t kAirSteps = 32;
// farthest: something stands there, and the ray ends.
AirAlong air_along(const AirTables& tables, double height, glm::dvec3 direction, glm::dvec3 to_sun, uint32_t steps = kAirSteps, double farthest = 1e9);

// Air between the eye and the hills: over a few kilometres near the ground it is the same everywhere, and so is the light in it. Then the walk
// has a closed form, short enough for every pixel (shaders/air_near.slang). Whatever stands infinitely far away would have the colour `far`.
struct AirNear {
    glm::dvec3 lost = {};                              // share of light lost per kilometre, for the three colours of the air
    glm::dvec3 clear = {}, molecules = {}, haze = {};  // `far` is the first, plus the second times molecule_phase, plus the third times haze_phase
};
// sun: sine of its height. direct: share of the sunlight that comes through between clouds; veiled: share that comes through them, from everywhere.
AirNear air_near(const AirTables& tables, double sun, double direct = 1, double veiled = 0);
struct AirBetween {
    glm::dvec3 light = {}, through = {};               // for a screen; what the air adds, and the share it leaves of what is behind
};
// cosine: of the angle between the ray and the way to the sun; in_sun: share of the way on which the sun gets to the air.
AirBetween air_between(const AirNear& air, double kilometres, double cosine, double in_sun = 1);
double air_in_sun(double kilometres);       // a guess: little between houses, nearly all of it before a far hill

// Where the sun stands, seen from a place on Earth.
struct SunPlace {
    double elevation = 0, compass = 0;   // degrees; compass: 0 north, 90 east
};
// hours: 0 to 24, sun time: at 12 it is highest. day: of the year, from 1. The air bends
// light, so that near the horizon one sees the sun half a degree higher than it is.
SunPlace sun_place(double hours, double latitude, double day);
