// Checks that every scene of ours must pass, without a GPU: closed from
// inside, nothing inside out, no two surfaces in the same place, sensible
// materials and camera poses. The programs check_* add what is special.
#pragma once

#include "mesh_builder.h"   // Rng
#include "ray_scene.h"

#include "base/camera_path.h"
#include "base/log.h"

#include <filesystem>
#include <format>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

// Counts, and logs the first 120.
void problem(const std::string& text);
template <typename... Args>
void problem(std::format_string<Args...> fmt, Args&&... args)
{
    problem(std::format(fmt, std::forward<Args>(args)...));
}
int problems();

// Damage, to see whether the checks notice: this object is gone. It stays in the
// list without a triangle, because nodes find their objects by number.
void take_away(ModelData& model, Instance& instance);

struct SceneLimits {
    glm::vec3 lowest, highest;    // cameras stay inside
    size_t triangles;
    float glow;                   // the brightest lamp
    size_t lamps;                 // glowing triangles
    float hurry = 2.0f;           // metres per second that a flight may reach
};

// Whether a ray that hit nothing is allowed to: it left towards the sky.
using WayOut = std::function<bool(glm::vec3 origin, glm::vec3 direction)>;
struct RayCount {
    size_t rays = 0, leaks = 0, backs = 0;
};
// A ray from inside must end at something, on its front, or leave by a way out.
void check_ray(const RayScene& scene, const WayOut& out, glm::vec3 origin, glm::vec3 direction, RayCount& count);
glm::vec3 random_direction(Rng& rng);

// facing_alike: only if both look the same way. What stands on a floor has a bottom in the same place as the floor, but nobody sees either;
// only two that are seen from the same side can flicker.
void check_overlaps(const RayScene& scene, bool facing_alike = false);
void check_materials(const ModelData& model, float glow_limit);
void check_signs(const ModelData& model);   // what glows with a picture shows one by day as well
void signs_go_blank(ModelData& model);      // damage for that
// Thin cloth lets a fifth to two fifths of the light through; clothes and canvas none. Materials whose names begin like these.
void check_cloth(const ModelData& model, std::initializer_list<const char*> thin, std::initializer_list<const char*> thick);
// Damage for that: cloth of these names lets as much through.
void cloth_lets_through(ModelData& model, std::initializer_list<const char*> names, float share);
void check_poses(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits);
// The camera poses of a file: "<name> | ... --camera <pose> ...", # for remarks.
struct NamedPose {
    std::string name;
    CameraPose pose;
};
std::vector<NamedPose> read_poses(const std::filesystem::path& file);
// The keys of a flight (camera_path.h); empty, and a problem, if the file is not one.
std::vector<CameraKey> read_flight(const std::filesystem::path& file);
// The camera must keep clear of everything, and move and turn calmly.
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
// Somebody who walks: the last thing in the scene, bent by joints, first the
// clothes and then the legs, and whatever hangs on the same joints.
// Soles do not slide; legs stay inside the clothes; nothing is walked through;
// the cameras have room, that of the flight at the time it is there; and
// where the walk starts again, nobody sees somebody vanish but `far_views`.
struct WalkLimits {
    size_t triangles;
    std::vector<std::string> far_views;
};
void check_walk(ModelData& model, const std::vector<NamedPose>& views, const std::vector<CameraKey>& flight, const WalkLimits& limits);
void check_size(const RayScene& scene, const SceneLimits& limits);

// Loads the model; a warning in the log is a problem too.
bool load_quietly(const std::filesystem::path& gltf, const std::filesystem::path& log_file, ModelData& model);
