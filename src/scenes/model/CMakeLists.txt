target_sources(vkplay_scenes PRIVATE model_scene.cpp model_settings.cpp model_panel.cpp opening.cpp things_script.cpp raster.cpp gbuffer_rays.cpp lighting.cpp surroundings.cpp air_effects.cpp enlarging.cpp)

vkplay_compile_shaders(model_shaders model.slang traced.slang lighting.slang)
add_dependencies(vkplay_scenes model_shaders)

add_executable(check_model check_model.cpp)
target_link_libraries(check_model PRIVATE vkplay_base)

# What --set does with each name.
add_executable(test_things test_things.cpp)
target_link_libraries(test_things PRIVATE vkplay_scenes)
add_test(NAME things COMMAND test_things)
add_executable(test_model_settings test_model_settings.cpp)
target_link_libraries(test_model_settings PRIVATE vkplay_scenes)
add_test(NAME model_settings COMMAND test_model_settings ${CMAKE_CURRENT_SOURCE_DIR}/settings_recorded.txt)
add_executable(test_model_panel test_model_panel.cpp)
target_link_libraries(test_model_panel PRIVATE vkplay_scenes)
add_test(NAME model_panel COMMAND test_model_panel)
# How strongly areas come closer to each other, by the light outside.
add_executable(test_surroundings test_surroundings.cpp)
target_link_libraries(test_surroundings PRIVATE vkplay_scenes)
add_test(NAME surroundings COMMAND test_surroundings)
add_executable(test_enlarging test_enlarging.cpp)
target_link_libraries(test_enlarging PRIVATE vkplay_scenes)
add_test(NAME enlarging COMMAND test_enlarging)

# model_test(<name> <mode> [extra vkplay args...]): render the test scene,
# then inspect the picture.
set(MODEL_POSE "0,1.5,7,0,0")
function(model_test name mode)
    vkplay_run_test(${name} CODE 0
        ARGS --scene model --validate --camera ${MODEL_POSE} --screenshot ${TEST_OUT}/${name}.png ${ARGN})
    if(mode STREQUAL "exposure")
        set(other ${TEST_OUT}/model_exposure_bright.png)
    endif()
    add_test(NAME ${name}_content COMMAND check_model ${TEST_OUT}/${name}.png ${MODEL_POSE} ${mode} ${other})
    set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name}_png)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED ${name}_png)
endfunction()
model_test(model_lit lit)
model_test(model_roughness roughness --set view=3 --set tonemapper=2)
model_test(model_metallic metallic --set view=4 --set tonemapper=2)
# Do rays find what the rasterizer draws? In every scene with odd objects.
model_test(model_rays rays --set view=8 --set tonemapper=2)
model_test(model_color color --set view=1 --set tonemapper=2)
model_test(model_normals normals --set view=2 --set tonemapper=2)
model_test(model_geometric geometric --set view=6 --set tonemapper=2)
model_test(model_exposure exposure --set exposure=-3 --set tonemapper=2)

# Lit in groups of 8x8 pixels: a size that is no multiple must be lit to its edge.
model_test(model_edges edges --size 1283x717)
# The triangles' own normals from behind: turned to this side.
vkplay_run_test(model_geometric_back CODE 0 ARGS --scene model --validate --camera 0,1.5,-7,180,0
    --set view=6 --set tonemapper=2 --screenshot ${TEST_OUT}/model_geometric_back.png)
add_test(NAME model_geometric_back_content COMMAND check_model ${TEST_OUT}/model_geometric_back.png 0,1.5,-7,180,0 geometric_back)
set_tests_properties(model_geometric_back PROPERTIES FIXTURES_SETUP model_geometric_back_png)
set_tests_properties(model_geometric_back_content PROPERTIES FIXTURES_REQUIRED model_geometric_back_png)

# The same place two stops brighter, for model_exposure.
vkplay_run_test(model_exposure_bright CODE 0 ARGS --scene model --camera ${MODEL_POSE} --set exposure=-1 --set tonemapper=2
    --screenshot ${TEST_OUT}/model_exposure_bright.png)
set_tests_properties(model_exposure_bright PROPERTIES FIXTURES_SETUP model_exposure_png)

vkplay_run_test(model_back CODE 0 ARGS --scene model --validate --camera 0,1.5,-7,180,0
    --set sun_azimuth=-132.5 --screenshot ${TEST_OUT}/model_back.png)
add_test(NAME model_back_content COMMAND check_model ${TEST_OUT}/model_back.png 0,1.5,-7,180,0 back)
set_tests_properties(model_back PROPERTIES FIXTURES_SETUP model_back_png)
set_tests_properties(model_back_content PROPERTIES FIXTURES_REQUIRED model_back_png)

vkplay_run_test(model_missing CODE 1 REGEX "no-such-model.glb"
    ARGS --model no-such-model.glb --screenshot ${TEST_OUT}/model_missing.png)
vkplay_run_test(model_with_other_scene CODE 2 REGEX "--model"
    ARGS --scene shapes --model x.glb --screenshot ${TEST_OUT}/x.png)
vkplay_run_test(set_unknown_name CODE 1 REGEX "no-such-setting"
    ARGS --scene model --set no-such-setting=1 --screenshot ${TEST_OUT}/set_unknown.png)
# Its start pose, HDR image and depth buffer through every resize.
vkplay_run_test(model_selftest CODE 0 ARGS --scene model --validate --selftest)
set_tests_properties(model_selftest PROPERTIES RUN_SERIAL ON)

# Skipping objects out of view must not change the picture. The pose cuts
# through the row of spheres.
set(expected_0 "drawing 17 of 17 objects")
set(expected_1 "drawing ([1-9]|1[0-6]) of 17 objects")
foreach(culling 0 1)
    vkplay_run_test(model_culling_${culling} CODE 0 REGEX "${expected_${culling}}" ARGS --scene model --camera -2.6,0.7,1.5,-30,-5 --set culling=${culling}
        --screenshot ${TEST_OUT}/model_culling_${culling}.png)
    set_tests_properties(model_culling_${culling} PROPERTIES FIXTURES_SETUP model_culling)
endforeach()
add_test(NAME model_culling_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/model_culling_0.png ${TEST_OUT}/model_culling_1.png)
set_tests_properties(model_culling_same_picture PROPERTIES FIXTURES_REQUIRED model_culling)

# Drawing depth first must not change the picture either.
vkplay_run_test(model_no_depth_first CODE 0 ARGS --scene model --camera ${MODEL_POSE} --validate --set depth_first=0
    --screenshot ${TEST_OUT}/model_no_depth_first.png)
set_tests_properties(model_no_depth_first PROPERTIES FIXTURES_SETUP model_no_depth_first)
add_test(NAME model_depth_first_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/model_lit.png ${TEST_OUT}/model_no_depth_first.png)
set_tests_properties(model_depth_first_same_picture PROPERTIES FIXTURES_REQUIRED "model_no_depth_first;model_lit_png")

# Real models (cmake -P scripts/fetch-models.cmake). Reported as skipped when
# they are not there; the pictures are for looking at.
foreach(model DamagedHelmet MetalRoughSpheres Sponza)
    set(file ${CMAKE_SOURCE_DIR}/assets/downloaded/${model}/glTF/${model}.gltf)
    vkplay_run_test(real_${model} CODE 0 ARGS --model ${file} --validate --screenshot ${TEST_OUT}/real_${model}.png)
    if(NOT EXISTS ${file})
        set_tests_properties(real_${model} PROPERTIES DISABLED ON)
    endif()
endforeach()

# ---- Many of them beside each other --------------------------------------------
include(copies_tests.cmake)
include(opening_tests.cmake)

# ---- Shadows ----------------------------------------------------------------
add_executable(check_shadows check_shadows.cpp)
target_link_libraries(check_shadows PRIVATE vkplay_base)
include(shadow_poses.cmake)

# The checker describes the scene a second time; both must be the same.
set(shadow_cameras "")
foreach(name ${SHADOW_POSES} soft)
    string(REGEX REPLACE "^[a-z]+:" "" camera ${SHADOW_${name}})
    list(APPEND shadow_cameras ${camera})
endforeach()
add_test(NAME shadow_checker_knows_the_scene
    COMMAND check_shadows --scene ${CMAKE_SOURCE_DIR}/assets/models/shadow_scene.gltf ${shadow_cameras})

# book-begin: shadow-breakages
# The checker tested on pictures it makes itself: a right one (0) must pass
# from every pose, and one broken on purpose must be noticed from the pose
# that is there for it. `check_shadows` lists what the numbers mean;
# `check_shadows --catch <N> <all poses>` prints who notices what.
foreach(name ${SHADOW_POSES} soft)
    add_test(NAME shadow_checker_passes_${name} COMMAND check_shadows --catch 0 ${name}=${SHADOW_${name}})
endforeach()
foreach(pair 1:wide 2:holes 3:wide 4:box 5:holes 6:shelf 7:shelf 8:shelf 9:room 10:sheets 11:box 12:post 13:shelf 14:room
        15:near 15:middle 15:far 16:sheets 17:soft 18:soft 19:soft 20:soft)
    string(REGEX MATCH "^([0-9]+):([a-z]+)$" pair ${pair})
    set(name ${CMAKE_MATCH_2})
    add_test(NAME shadow_checker_catches_${CMAKE_MATCH_1}_${name} COMMAND check_shadows --catch ${CMAKE_MATCH_1} ${name}=${SHADOW_${name}})
endforeach()
# book-end: shadow-breakages

# The same through picture files, as the renderer's pictures will arrive.
string(REGEX REPLACE "^[a-z]+:" "" camera ${SHADOW_wide})
foreach(breakage 0 2)
    set(file ${TEST_OUT}/shadow_simulated_${breakage}.png)
    add_test(NAME shadow_simulated_${breakage} COMMAND check_shadows --simulate ${breakage} --out ${file} ${camera})
    add_test(NAME shadow_simulated_${breakage}_content COMMAND check_shadows ${file} ${camera})
    set_tests_properties(shadow_simulated_${breakage} PROPERTIES FIXTURES_SETUP shadow_simulated_${breakage})
    set_tests_properties(shadow_simulated_${breakage}_content PROPERTIES FIXTURES_REQUIRED shadow_simulated_${breakage})
endforeach()
set_tests_properties(shadow_simulated_2_content PROPERTIES PASS_REGULAR_EXPRESSION "by object:  ground [0-9]+\n.*expected 255, got 0 0 0.*shadows WRONG")

# Against the real renderer. Needs view 7 (sun visibility), sun_size and shadow_rays:
include(shadow_tests.cmake)

# ---- Path tracer ------------------------------------------------------------
add_subdirectory(cpu)
add_executable(check_path check_path.cpp)
target_link_libraries(check_path PRIVATE vkplay_base)
include(path_tests.cmake)
include(view_rays_tests.cmake)
include(town_tests.cmake)

# ---- Motion and temporal anti-aliasing ----------------------------------------
include(taa_tests.cmake)
include(change_tests.cmake)
include(stream_tests.cmake)
include(things_tests.cmake)
include(growing_tests.cmake)

# ---- Bloom and automatic exposure ----------------------------------------------
include(lens_tests.cmake)

# ---- The path tracer against the independent one on the CPU ------------------
include(reference_tests.cmake)

# ---- Lamps chosen on purpose --------------------------------------------------
include(light_tests.cmake)

# ---- Path-traced light in real time -------------------------------------------
include(realtime_tests.cmake)
include(free_lamp_tests.cmake)
include(glass_tests.cmake)
include(round_tests.cmake)
include(shine_tests.cmake)
include(clear_tests.cmake)

# ---- Night --------------------------------------------------------------------
include(night_tests.cmake)
include(day_tests.cmake)

# ---- Fog ----------------------------------------------------------------------
include(fog_tests.cmake)
include(steam_tests.cmake)
include(rain_tests.cmake)
include(particle_tests.cmake)
include(wet_tests.cmake)
include(ages_tests.cmake)

# ---- Things that move ----------------------------------------------------------
include(moving_tests.cmake)
include(skin_tests.cmake)
include(land_tests.cmake)
include(lake_tests.cmake)
include(people_tests.cmake)
include(walk_tests.cmake)
include(moving_shadow_tests.cmake)

# Barriers: after all of the above, since it uses all of it.
include(waiting_tests.cmake)
