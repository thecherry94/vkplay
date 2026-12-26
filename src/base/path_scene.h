// What rays need to know: the scene they are sent through, and the light in it. Whoever sends some is given these two, be it for
// surfaces (pathtracer.h, realtime_paths.h), for fog, steam and rain, or only to look what stands there.
#pragma once

#include "base/ages_data.h"
#include "base/day_sky.h"     // AirNearData
#include "base/environment.h"
#include "base/light_list.h"
#include "base/moving.h"      // WaysRef
#include "base/panes.h"
#include "base/rain_data.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// EnvironmentRef of shaders/environment.slang as it lies behind an address:
// packed, unlike the one in base/environment.h for push constants.
struct PathEnvironment {
    VkDeviceAddress texels = 0, rows = 0, columns = 0;
    glm::uvec4 size = {};
    glm::vec4 params = {};
};
inline PathEnvironment path_environment(const Environment& environment)
{
    const EnvironmentRef ref = environment_ref(environment);
    return {ref.texels, ref.rows, ref.columns, ref.size, ref.params};
}

// Everything that a path meets.
struct PathScene {
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
    VkDescriptorSet textures = VK_NULL_HANDLE;           // of the TextureTable
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    PathEnvironment environment;
    VkDeviceAddress triangles = 0, first_triangles = 0;  // FastTriangles; 0: not there
    bool shared_triangles = false;                       // FastTriangles::placed
    LightListRef lights;                                 // may be empty
    RainData rain;                                       // for the rings on puddles
    AgeData age;                                         // how used things look
    bool deforms = false;                                // something in it has a skin that moves
    bool clear = false;                                  // there are clear bodies: solid glass, water
    std::vector<VkRect2D> lake_areas;                    //   likewise the water of a lake, which has a pass of its own (lake.h)
    std::vector<VkRect2D> clear_areas, pool_areas;       //   in this frame at most here on the screen, those in the pool's own water apart; for real-time paths
    VkDeviceAddress water = 0;                           // the pool among them, if one is known (water.h),
    uint32_t water_moment = 0;                           //   and this number changes whenever its surface has
    Leafy leaves = kNoLeaves;                            // there are leaves that light goes through, or things without a skin
    bool panes = false;                                  // there is thin glass,
    std::vector<VkRect2D> pane_areas;                    //   and in this frame at most here (panes.h),
    PaneSheets pane_sheets;                              //   on the screen and in the world; for real-time paths
    bool moves = false;                                  // something in it does,
    uint32_t version = 0;                                //   and this number changes whenever it has
    WaysRef ways;                                        // how far things have come that rays meet
    AirNearData air;                                     // between the things, only with a time of day
    CloudShade shade;                                    // where clouds take the sun away
};
struct PathLight {
    glm::vec4 to_sun = {};           // xyz: unit vector, w: the sun's apparent radius, as a tangent; 0: a point
    glm::vec4 sun_light = {};        // rgb: light arriving from the sun, w: strength of the environment
};
