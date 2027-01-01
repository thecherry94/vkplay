// The renderer as a game sees it. A scene of its own (Scene::drives) keeps a Stage, hands create, resize, draw, ui, set and destroy on to it, and between two frames
// says what is where:
//
//     std::unique_ptr<Stage> stage = make_stage({.runs = {{Kind::Moves, 40, {"fighter"}}}, .only_patterns = true, .lamps = true});
//     const Handle ship = stage->spawn(0, stage->mesh("fighter"), world);      // after create; seen a tenth of a second later at most, with now = true in the next frame
//     stage->move(0, ship, world);                                             // every frame, if you like
//     lamp_add(stage->lamps(), {...});
//
// The scene that --model shows is a Stage without any wish, so there is only one renderer.
#pragma once

#include "base/effects.h"
#include "base/free_lamps.h"
#include "base/scene.h"
#include "base/space_bodies.h"
#include "scenes/model/things_script.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

struct StageWish {
    std::vector<ThingsScript::Run> runs;    // room for what comes and goes; meshes by the names of objects in the file of SceneInit::model
    bool only_patterns = false;             // the objects of the file say what the meshes are called and look like, and are not there themselves
    bool lamps = false;                     // some will burn soon: their shaders are made at the start
    std::optional<MeshRoom> room = {};      // for meshes that arrive from files; `runs` with `parts` are places for them (base/meshes.h)
    bool effects = false;                   // shots, flashes, smoke, stars (base/effects.h)
};

class Stage : public Scene {
public:
    // A number for `spawn`, by the name of an object. UINT32_MAX: no run has it.
    virtual uint32_t mesh(std::string_view name) const = 0;
    // As in base/comings.h.
    virtual Handle spawn(uint32_t run, uint32_t mesh, const glm::mat4& world, bool now = false) = 0;
    virtual bool move(uint32_t run, Handle thing, const glm::mat4& world) = 0;
    virtual bool remove(uint32_t run, Handle thing, bool now = false) = 0;
    // A mesh that arrives while the scene runs: one object of a file, into a berth of StageWish::room. Nobody waits for it.
    virtual Handle arrives(const std::filesystem::path& file, std::string_view object, uint32_t berth) = 0;
    enum class Arriving : uint8_t { Comes, Ready, Never };
    virtual Arriving how_far(Handle mesh) const = 0;
    virtual Handle spawn(uint32_t run, Handle mesh, const glm::mat4& world, bool now = false) = 0;      // Ready only
    virtual bool leaves(Handle mesh) = 0;   // false: something of it still stands there; ask again in a later frame. True: it is gone, and its berth will be free some frames later
    virtual bool finish_arriving() = 0;     // waits, between two frames, until all that was asked for is Ready or Never. False: the card is lost
    // The triangles of a mesh as they lie on the card, for whoever draws it once more, beside the picture (scenes/space/holo_shown.h). Ask again in every frame: what has arrived may leave.
    struct Lies : MeshShape {
        VkBuffer indices = VK_NULL_HANDLE;  // 32 bits each, counted from Part::first_vertex
        VkDeviceAddress positions = 0;      // three floats each
    };
    virtual Lies lies(uint32_t mesh) const { return (void)mesh, Lies{}; }
    virtual Lies lies(Handle mesh) const { return (void)mesh, Lies{}; }         // of one that has arrived
    virtual FreeLamps& lamps() = 0;
    virtual Effects& effects() = 0;         // only drawn if the wish has them
    // In space (setting `space`): suns' planets and moons as they stand in the next frame (base/space_bodies.h). Say it in every frame, always in the same order; without it there is the one planet of the settings.
    virtual void bodies(const SpaceBodies& bodies) = 0;
    // A hall with air in it, in which lamps have beams: a cylinder (FogSettings::room). density: share of the light lost per metre; 0: none. Say it in every frame, or it stays where it was.
    virtual void air(const glm::vec3& middle, float radius, const glm::vec3& axis, float half_length, float density, float forward) = 0;
    // The middle of the world has moved: everything there is, lamps too, stands `by` further on. Say it once between two frames, and give the same in SceneView::shifted; then nobody sees it.
    // Whole metres keep the most digits. Only with only_patterns, since nothing else of a file can be moved; false: it cannot be done here.
    virtual bool shift(glm::vec3 by) = 0;
};

std::unique_ptr<Stage> make_stage(StageWish wish);
