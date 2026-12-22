// Checks that every scene of ours must pass, without a GPU: closed from
// inside, nothing inside out, no two surfaces in the same place, sensible
// materials and camera poses. The programs check_* add what is special.
#pragma once

#include "mesh_builder.h"   // Rng
#include "ray_scene.h"

#include "base/log.h"

#include <filesystem>
#include <format>
#include <functional>
#include <string>
#include <vector>

// Counts, and logs the first forty.
void problem(const std::string& text);
template <typename... Args>
void problem(std::format_string<Args...> fmt, Args&&... args)
{
    problem(std::format(fmt, std::forward<Args>(args)...));
}
int problems();

struct SceneLimits {
    glm::vec3 lowest, highest;    // cameras stay inside
    size_t triangles;
    float glow;                   // the brightest lamp
    size_t lamps;                 // glowing triangles
};

// Whether a ray that hit nothing is allowed to: it left towards the sky.
using WayOut = std::function<bool(glm::vec3 origin, glm::vec3 direction)>;
struct RayCount {
    size_t rays = 0, leaks = 0, backs = 0;
};
// A ray from inside must end at something, on its front, or leave by a way out.
void check_ray(const RayScene& scene, const WayOut& out, glm::vec3 origin, glm::vec3 direction, RayCount& count);
glm::vec3 random_direction(Rng& rng);

void check_overlaps(const RayScene& scene);
void check_materials(const ModelData& model, float glow_limit);
void check_poses(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits);
// A flight: lines "<seconds> <x> <y> <z> <yaw> <pitch>", # for remarks. Between
// them the camera follows flight_at(); it must keep clear of everything, and
// move and turn calmly.
struct FlightKey {
    float time;
    glm::vec3 position;
    float yaw, pitch;
};
FlightKey flight_at(const std::vector<FlightKey>& keys, float time);
void check_flight(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits);
// Whatever `hangs`: it touches one other object, what it hangs from, and nothing else.
void check_hanging(const RayScene& scene, const std::function<bool(const NodeData&)>& hangs, size_t expected);
// What moves by itself: no jump where a movement starts again, no hurry,
// nothing touched that is not touched before anything has moved, and lamps that
// keep their size and stay near their place. It moves the instances about.
struct MoveLimits {
    float fastest;    // metres per second, of any corner
    float widest;     // degrees away from the pose in the file
    float astray;     // metres that any corner of a lamp gets away from its place
    size_t lamps;     // that move, exactly
};
void check_moves(ModelData& model, const MoveLimits& limits);
void check_size(const RayScene& scene, const SceneLimits& limits);

// Loads the model; a warning in the log is a problem too.
bool load_quietly(const std::filesystem::path& gltf, const std::filesystem::path& log_file, ModelData& model);
