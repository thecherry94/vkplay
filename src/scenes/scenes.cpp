#include "scenes/scenes.h"

#include "scenes/model/model_scene.h"
#include "scenes/model/model_settings.h"
#include "scenes/shapes/shapes_scene.h"
#include "scenes/space/space_scene.h"
#include "scenes/triangle/triangle_scene.h"

namespace {

const SceneEntry kScenes[] = {
    {"shapes", "textured cube and sphere on a checkered ground, one sun", make_shapes_scene},
    {"model", "a glTF file (--model), physically based materials, sun and sky", make_model_scene, model_settings_help},
    {"space", "a fight in space: fly, shoot, three waves of enemies", make_space_scene, space_settings_help},
    {"triangle", "one coloured triangle, no vertex buffer", make_triangle_scene},
};

}   // namespace

std::span<const SceneEntry> scene_list()
{
    return kScenes;
}

const SceneEntry* scene_find(std::string_view name)
{
    for (const SceneEntry& entry : kScenes) {
        if (name == entry.name) return &entry;
    }
    return nullptr;
}
