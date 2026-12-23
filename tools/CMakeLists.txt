# Small programs that produce files we commit. Not part of the renderer.
add_executable(make_uv_grid make_uv_grid.cpp)
target_link_libraries(make_uv_grid PRIVATE vkplay_warnings stb)

# assets/models/test_scene.*
add_executable(make_test_model make_test_model.cpp)
target_link_libraries(make_test_model PRIVATE vkplay_base stb)

# assets/models/shadow_scene.*
add_executable(make_shadow_scene make_shadow_scene.cpp)
target_link_libraries(make_shadow_scene PRIVATE vkplay_base stb)

# assets/models/path_scene.*
add_executable(make_path_scene make_path_scene.cpp)
target_link_libraries(make_path_scene PRIVATE vkplay_base)

# assets/models/wall_scene.*
add_executable(make_wall_scene make_wall_scene.cpp)
target_link_libraries(make_wall_scene PRIVATE vkplay_base)

# Numbers about glTF files: counts, loading time, how tangents compare.
add_executable(model_stats model_stats.cpp)
target_link_libraries(model_stats PRIVATE vkplay_base)

# What scene data weighs on the GPU, and what packing it costs in precision.
add_executable(data_stats data_stats.cpp)
target_link_libraries(data_stats PRIVATE vkplay_base bc7enc)

# assets/models/showcase: "the dyer's court", our own scene for pictures.
add_executable(make_showcase make_showcase.cpp model_file.cpp mesh_builder.cpp showcase_textures.cpp paint.cpp)
target_link_libraries(make_showcase PRIVATE vkplay_base stb)

# assets/models/night_alley: "the umbrella mender's lane", our second scene.
add_executable(make_night_alley night_alley/main.cpp night_alley/common.cpp night_alley/textures.cpp night_alley/street.cpp
    night_alley/houses.cpp night_alley/shops.cpp night_alley/signs.cpp night_alley/things.cpp night_alley/wind.cpp night_alley/walker.cpp night_alley/raincoat.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(make_night_alley PRIVATE vkplay_base stb)

# A picture of any glTF file without a GPU, for building scenes.
add_executable(preview_model preview_model.cpp ray_scene.cpp)
target_link_libraries(preview_model PRIVATE vkplay_base)

add_executable(check_showcase check_showcase.cpp scene_checks.cpp mesh_builder.cpp ray_scene.cpp)
target_link_libraries(check_showcase PRIVATE vkplay_base)
set(showcase ${CMAKE_SOURCE_DIR}/assets/models/showcase)
file(MAKE_DIRECTORY ${TEST_OUT}/runs/showcase)
add_test(NAME showcase_scene COMMAND check_showcase ${showcase}/showcase.gltf ${showcase}/poses.txt WORKING_DIRECTORY ${TEST_OUT}/runs/showcase)
set_tests_properties(showcase_scene PROPERTIES TIMEOUT 300)
# The check itself, on a scene damaged on purpose. In release builds only:
# unoptimised, each run takes about a minute.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(damage leak crack inside_out coplanar texture)
        add_test(NAME showcase_check_catches_${damage}
            COMMAND check_showcase ${showcase}/showcase.gltf ${showcase}/poses.txt --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/showcase)
    endforeach()
endif()

add_executable(check_night_alley check_night_alley.cpp scene_checks.cpp mesh_builder.cpp ray_scene.cpp)
target_link_libraries(check_night_alley PRIVATE vkplay_base)
set(alley ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
file(MAKE_DIRECTORY ${TEST_OUT}/runs/night_alley)
add_test(NAME night_alley_scene COMMAND check_night_alley ${alley}/night_alley.gltf ${alley}/poses.txt WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
add_test(NAME night_alley_walks COMMAND check_night_alley ${alley}/night_alley_walker.gltf walks WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
add_test(NAME night_alley_moves COMMAND check_night_alley ${alley}/night_alley_moving.gltf moves WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
set_tests_properties(night_alley_scene night_alley_moves night_alley_walks PROPERTIES TIMEOUT 300)
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(damage leak inside_out coplanar texture lamp water crowd)
        add_test(NAME night_alley_check_catches_${damage}
            COMMAND check_night_alley ${alley}/night_alley.gltf ${alley}/poses.txt --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
    endforeach()
    foreach(damage knees slide detour early)
        add_test(NAME night_alley_walks_catches_${damage}
            COMMAND check_night_alley ${alley}/night_alley_walker.gltf walks --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
    endforeach()
    foreach(damage lamp_wanders lamp_grows jump hurry collision meeting)
        add_test(NAME night_alley_moves_catches_${damage}
            COMMAND check_night_alley ${alley}/night_alley_moving.gltf moves --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
    endforeach()
endif()

# assets/models/motion_scene.*, moving_scene.*, moving_lamps.*
add_executable(make_motion_scene make_motion_scene.cpp)
target_link_libraries(make_motion_scene PRIVATE vkplay_base stb)

# assets/models/reference/*
add_executable(make_reference_scenes make_reference_scenes.cpp)
target_link_libraries(make_reference_scenes PRIVATE vkplay_warnings glm::glm stb)
