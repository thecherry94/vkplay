#include "scenes/space/cockpit.h"
#include "scenes/space/steering.h"

#include <algorithm>
#include <cmath>

using glm::vec3;

namespace {

constexpr Seat kSparrow = {
    .room = "cockpit", .stick = "cockpit_stick", .throttle = "cockpit_throttle", .glass = nullptr, .cabin = nullptr, .own = false, .eyes = kEyes,
    .screens = {{{0, -0.365f, -0.780f}, 0.330f, 0.190f}, {{-0.345f, -0.350f, -0.720f}, 0.245f, 0.190f}, {{0.345f, -0.350f, -0.720f}, 0.245f, 0.190f}, {{-0.545f, -0.430f, -0.260f}, 0.150f, 0.115f}, {{0.545f, -0.430f, -0.260f}, 0.150f, 0.115f}},
    .stick_at = {0.500f, -0.462f, -0.550f}, .warnings = {0.330f, -0.203f, -0.735f}, .warnings_wide = 1, .hologram = {0, -0.181f, -0.985f}, .alarm = {0, 0.40f, -0.60f}, .screen_light = 0.34f * vec3(0.30f, 0.66f, 1.0f),
    .lamps = {{{0, 0.41f, 0.32f}, {0, -1, -0.45f}, 75, 0.80f * vec3(1.0f, 0.80f, 0.58f)}}};              // behind the head, for whoever looks for a switch

// Astride the gun: white light from above, and from below what the breech glows with.
constexpr Seat kShrike = {
    .room = "cockpit_shrike", .stick = "stick_shrike", .throttle = "throttle_shrike", .glass = "shrike_glass", .cabin = "shrike_cabin", .own = true, .eyes = {0, 1.72, -4.50},
    .screens = {{{0, -0.392f, -0.770f}, 0.350f, 0.205f}, {{-0.475f, -0.352f, -0.665f}, 0.268f, 0.203f}, {{0.475f, -0.352f, -0.665f}, 0.268f, 0.203f}, {{-0.835f, -0.415f, -0.255f}, 0.176f, 0.135f}, {{0.835f, -0.415f, -0.255f}, 0.176f, 0.135f}},
    .stick_at = {0.590f, -0.512f, -0.400f}, .warnings = {0.400f, -0.196f, -0.850f}, .warnings_wide = 1.1f, .hologram = {0, -0.160f, -0.985f}, .alarm = {0, 0.42f, 0.08f}, .screen_light = 0.24f * vec3(0.52f, 0.78f, 1.0f),
    .lamps = {{{0, 0.42f, 0.06f}, {0, -1, 0.10f}, 50, 0.85f * vec3(1.0f, 0.88f, 0.70f)}, {{-0.95f, -0.02f, 0.75f}, {0.1f, -1, -0.15f}, 62, 0.36f * vec3(1.0f, 0.85f, 0.66f)}, {{0.95f, -0.02f, 0.75f}, {-0.1f, -1, -0.15f}, 62, 0.36f * vec3(1.0f, 0.85f, 0.66f)},
              {{0, -0.60f, -0.62f}, {0, -1, -0.35f}, 72, 0.30f * vec3(1.0f, 0.42f, 0.12f)}, {{0, -1.12f, -1.25f}, {0, 1, 0.2f}, 85, 0.30f * vec3(1.0f, 0.36f, 0.08f)}}};

// A bubble of glass: light as ice, and little of it.
constexpr Seat kGyrfalcon = {
    .room = "cockpit_gyrfalcon", .stick = "stick_gyrfalcon", .throttle = "throttle_gyrfalcon", .glass = "gyrfalcon_glass", .cabin = "gyrfalcon_cabin", .own = true, .eyes = {0, 1.92, -8.30},
    .screens = {{{0, -0.440f, -0.725f}, 0.330f, 0.190f}, {{-0.330f, -0.427f, -0.645f}, 0.262f, 0.190f}, {{0.330f, -0.427f, -0.645f}, 0.262f, 0.190f}, {{-0.655f, -0.420f, -0.330f}, 0.150f, 0.115f}, {{0.655f, -0.420f, -0.330f}, 0.150f, 0.115f}},
    .stick_at = {0.500f, -0.470f, -0.360f}, .warnings = {0.300f, -0.272f, -0.850f}, .warnings_wide = 1.1f, .hologram = {0, -0.258f, -0.985f}, .alarm = {0, 0.36f, 0.24f}, .screen_light = 0.26f * vec3(0.40f, 0.80f, 1.0f),
    .lamps = {{{0, 0.35f, 0.28f}, {0, -1, 0.05f}, 50, 0.75f * vec3(0.86f, 0.94f, 1.0f)}, {{-0.70f, -0.06f, 0.70f}, {0.05f, -1, -0.15f}, 62, 0.20f * vec3(0.80f, 0.92f, 1.0f)}, {{0.70f, -0.06f, 0.70f}, {-0.05f, -1, -0.15f}, 62, 0.20f * vec3(0.80f, 0.92f, 1.0f)},
              {{0, -0.56f, -0.52f}, {0, -0.9f, -0.4f}, 78, 0.16f * vec3(0.55f, 0.90f, 1.0f)}}};

// The inside of an armoured car, at the left of the ship: amber light, and little of it.
constexpr Seat kBuzzard = {
    .room = "cockpit_buzzard", .stick = "stick_buzzard", .throttle = "throttle_buzzard", .glass = "buzzard_glass", .cabin = "buzzard_cabin", .own = true, .eyes = {-3.30, 2.97, -6.07},
    .screens = {{{0, -0.374f, -0.790f}, 0.372f, 0.214f}, {{-0.500f, -0.346f, -0.700f}, 0.262f, 0.203f}, {{0.500f, -0.346f, -0.700f}, 0.262f, 0.203f}, {{-0.840f, -0.380f, -0.270f}, 0.176f, 0.135f}, {{0.840f, -0.380f, -0.270f}, 0.176f, 0.135f}},
    .stick_at = {0.610f, -0.470f, -0.400f}, .warnings = {0.400f, -0.186f, -0.850f}, .warnings_wide = 1.1f, .hologram = {0, -0.140f, -1.010f}, .alarm = {0, 0.40f, 0.02f}, .screen_light = 0.24f * vec3(0.62f, 0.74f, 0.90f),
    .lamps = {{{0, 0.40f, 0.04f}, {0, -1, 0.10f}, 50, 0.75f * vec3(1.0f, 0.78f, 0.50f)}, {{-0.95f, -0.05f, 0.85f}, {0.1f, -1, -0.15f}, 62, 0.34f * vec3(1.0f, 0.74f, 0.45f)}, {{0.95f, -0.05f, 0.85f}, {-0.1f, -1, -0.15f}, 62, 0.34f * vec3(1.0f, 0.74f, 0.45f)},
              {{0, -0.58f, -0.60f}, {0, -1, -0.30f}, 75, 0.16f * vec3(1.0f, 0.62f, 0.28f)}}};

// The smallest bridge of a navy: white light from above, blue from below.
constexpr Seat kHarrier = {
    .room = "cockpit_harrier", .stick = "stick_harrier", .throttle = "throttle_harrier", .glass = "harrier_glass", .cabin = "harrier_cabin", .own = true, .eyes = {0, 2.80, -7.60},
    .screens = {{{0, -0.405f, -0.770f}, 0.350f, 0.205f}, {{-0.482f, -0.382f, -0.672f}, 0.262f, 0.203f}, {{0.482f, -0.382f, -0.672f}, 0.262f, 0.203f}, {{-0.850f, -0.450f, -0.235f}, 0.176f, 0.135f}, {{0.850f, -0.450f, -0.235f}, 0.176f, 0.135f}},
    .stick_at = {0.610f, -0.575f, -0.400f}, .warnings = {0.380f, -0.212f, -0.850f}, .warnings_wide = 1.1f, .hologram = {0, -0.150f, -0.992f}, .alarm = {0, 0.38f, 0.04f}, .screen_light = 0.24f * vec3(0.48f, 0.72f, 1.0f),
    .lamps = {{{0, 0.40f, 0.04f}, {0, -1, 0.10f}, 50, 0.85f * vec3(0.94f, 0.96f, 1.0f)}, {{-0.95f, -0.05f, 0.85f}, {0.1f, -1, -0.15f}, 62, 0.32f * vec3(0.92f, 0.95f, 1.0f)}, {{0.95f, -0.05f, 0.85f}, {-0.1f, -1, -0.15f}, 62, 0.32f * vec3(0.92f, 0.95f, 1.0f)},
              {{0, -0.62f, -0.52f}, {0, -1, -0.30f}, 75, 0.22f * vec3(0.34f, 0.56f, 1.0f)}}};

// Nobody of ours has ever sat in a ship of the raiders: these have no room of their own to be seen from inside, but there is glass, and somebody behind it. In a Bulwark two.
constexpr Seat raiders_seat(const char* glass, const char* cabin, const glm::dvec3& eyes)
{
    Seat s = kSparrow;
    s.glass = glass, s.cabin = cabin, s.eyes = eyes;
    return s;
}
constexpr Seat kLancer = raiders_seat("lancer_glass", "lancer_cabin", {0, 3.47, 1.25}), kBulwark = raiders_seat("bulwark_glass", "bulwark_cabin", {-0.66, 4.34, -7.95});

// A tub beside the engine: one bulb over his shoulder, and what the small screens throw at him. It shines down and not ahead: the screens look at him, and mirrored every lamp behind him into his eyes.
constexpr Seat kGnat = {
    .room = "cockpit_gnat", .stick = "stick_gnat", .throttle = "throttle_gnat", .glass = "gnat_glass", .cabin = "gnat_cabin", .own = true, .eyes = {0.84, 0.795, -1.535},
    .screens = {{{0, -0.388f, -0.752f}, 0.215f, 0.140f}, {{-0.262f, -0.358f, -0.686f}, 0.190f, 0.140f}, {{0.262f, -0.358f, -0.686f}, 0.190f, 0.140f}, {{-0.416f, -0.366f, -0.556f}, 0.112f, 0.086f}, {{0.416f, -0.366f, -0.556f}, 0.112f, 0.086f}},
    .stick_at = {0.390f, -0.470f, -0.360f}, .warnings = {0.300f, -0.218f, -0.735f}, .warnings_wide = 0.92f, .hologram = {0, -0.172f, -0.960f}, .alarm = {0, 0.20f, 0.30f}, .screen_light = 0.20f * vec3(0.55f, 0.78f, 0.90f),
    .lamps = {{{0.300f, 0.215f, 0.500f}, {-0.25f, -1, -0.20f}, 52, 0.46f * vec3(1.0f, 0.74f, 0.44f)}, {{-0.20f, 0.30f, 0.06f}, {0.1f, -1, 0.10f}, 48, 0.30f * vec3(1.0f, 0.74f, 0.44f)}, {{0, -0.52f, -0.60f}, {0, -1, -0.25f}, 75, 0.10f * vec3(1.0f, 0.66f, 0.34f)},
              {{-0.60f, -0.055f, -0.065f}, {-0.34f, 0.16f, 1}, 84, {0.26f, 0.21f, 0.15f}}}};            // outside: on the pipes at his left, and it lights the box over the engine

}   // namespace

const Seat& seat_of(ShipKind kind)
{
    return kind == ShipKind::Shrike ? kShrike : kind == ShipKind::Gyrfalcon ? kGyrfalcon : kind == ShipKind::Buzzard ? kBuzzard : kind == ShipKind::Harrier ? kHarrier : kind == ShipKind::Lancer ? kLancer : kind == ShipKind::Bulwark ? kBulwark : is_gnat(kind) ? kGnat : kSparrow;
}

// book-begin: screens
Glass screen_glass(const Seat& seat, Screen screen)
{
    const auto& s = seat.screens[std::min(static_cast<size_t>(screen), std::size(seat.screens) - 1)];
    const vec3 n = glm::normalize(-s.at), right = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, right);
    return {vec3(seat.eyes) + s.at + 0.0046f * n, right * s.wide * 0.5f, up * s.high * 0.5f};
}
// book-end: screens

StickAndThrottle hands(const Seat& seat, const CockpitState& s)
{
    const auto at = [&](float side) { return glm::translate(glm::mat4(1), vec3(seat.eyes) + vec3(side * seat.stick_at.x, seat.stick_at.y, seat.stick_at.z)); };
    return {at(1) * glm::mat4_cast(glm::quat(vec3(0.24f * s.turn.x, 0.10f * s.turn.y, 0.20f * std::clamp(s.turn.z + 0.7f * s.turn.y, -1.0f, 1.0f)))),
            at(-1) * glm::mat4_cast(glm::quat(vec3(0.50f - 0.92f * std::clamp(s.throttle, 0.0f, 1.0f), 0, 0)))};
}

float alarm_of(float hull, double air, double whole) { return std::max(std::clamp(1.5f - 2.0f * hull, 0.0f, 1.0f), air < whole ? 1.0f : 0.0f); }

// book-begin: beam-turns
vec3 beam_turns_at(const Seat& seat, vec3 barrel, vec3 end)
{
    constexpr float kAhead = 0.7f, kBeside = 1.6f;              // metres from the eyes: outside of the canopy, and of a picture that is twice and a half as wide as high
    const vec3 eyes = vec3(seat.eyes);
    const float z = eyes.z - kAhead, share = end.z < z && barrel.z > z ? (barrel.z - z) / (barrel.z - end.z) : 0.5f;
    vec3 at = glm::mix(barrel, end, share);
    const float side = barrel.x < eyes.x ? -1.0f : 1.0f;           // beside him, and he need not sit in the middle of his ship
    at.x = eyes.x + side * std::max(side * (at.x - eyes.x), kBeside);
    return at;
}
// book-end: beam-turns

std::vector<FreeLamp> cockpit_lamps(const Seat& seat, const CockpitState& s)
{
    std::vector<FreeLamp> out;
    const vec3 eyes = vec3(seat.eyes);
    if (s.power > 0) {
        for (const Screen k : {Screen::Middle, Screen::Left, Screen::Right}) {
            const Glass g = screen_glass(seat, k);
            const vec3 n = glm::normalize(glm::cross(g.right, g.up));
            out.push_back({.place = g.middle + 0.03f * n, .radius = 0.05f, .light = s.power * seat.screen_light, .ahead = n, .cone = 85, .edge = 30});
        }
        for (const SeatLamp& l : seat.lamps) if (l.cone > 0) out.push_back({.place = eyes + l.place, .radius = 0.04f, .light = s.power * l.light, .ahead = l.ahead, .cone = l.cone, .edge = 25});
    }
    if (s.alarm > 0.5f) {                                       // it swells and fades, once in a second
        const auto beat = static_cast<float>(0.5 + 0.5 * std::sin(6.2831853 * 1.1 * s.clock));
        out.push_back({.place = eyes + seat.alarm, .radius = 0.03f, .light = (s.alarm * 2 - 1) * beat * beat * 2.4f * vec3(1, 0.07f, 0.03f), .ahead = {0, -1, -0.2f}, .cone = 88, .edge = 40});
    }
    return out;
}
