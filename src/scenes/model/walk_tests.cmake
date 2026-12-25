# On foot (base/walker.h). Included after people_tests.cmake.
#   walker                    simple shapes with known answers, at four frame rates; no GPU (src/base/tests/test_walker.cpp)
#   walk_*                    walkers whom chance sends through our scenes for an hour, on the CPU (tools/check_walk)
#   world_rays_gpu_*          what the graphics card answers, against the same rays on the CPU (tools/tests/test_world_rays.cpp)
#   on_foot_gpu_*             the program itself, with a script instead of keys
set(models ${CMAKE_SOURCE_DIR}/assets/models)
set(lane ${models}/night_alley/night_alley.gltf)

# Never into a wall, never below the ground, never stuck for good, and hardly ever trembling. In a debug build a tenth of the time.
set(minutes 60)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(minutes 5)
endif()
set(walk_lane night_alley/night_alley_walker.gltf from=0.1,1.15,4.9 from=0,1.6,-3 from=0.2,1.6,-9 from=0,1.7,-14 from=3,1.6,-18)
set(walk_court showcase/showcase_leaves.gltf from=4.2,1.65,3.75 from=-4.3,1.6,-3.7 from=0.55,1.6,1.4 from=0.3,1.35,-1.4 from=0.9,1.75,-2.2)
set(walk_town town/town.gltf from=8,1.6,-18.7 from=26,1.7,-19 from=38,1.7,-64 from=10,1.7,-95 from=-47,1.7,-30)
foreach(scene lane court town)
    list(POP_FRONT walk_${scene} file)
    add_test(NAME walk_${scene} COMMAND check_walk ${models}/${file} minutes=${minutes} seed=1 ${walk_${scene}})
    set_tests_properties(walk_${scene} PROPERTIES TIMEOUT 600 PROCESSORS 4)
endforeach()
# 585: without rays from above nobody notices rails, tables and awnings. 580: walls are as far away as they were when he asked.
foreach(mistake "585;he (went through something|is in the ground)" "580;he trembles too often")
    list(POP_BACK mistake says)
    add_test(NAME walk_lane_break_${mistake} COMMAND check_walk ${lane} minutes=30 break=${mistake} from=0.1,1.15,4.9 from=0,1.6,-3 from=0.2,1.6,-9 from=0,1.7,-14 from=3,1.6,-18)
    set_tests_properties(walk_lane_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "FAIL ${says}" TIMEOUT 600 PROCESSORS 4)
endforeach()
# The script of the film leads through nothing, and along a wall.
add_test(NAME walk_by_script COMMAND check_walk ${models}/town/town.gltf walk=${models}/town/on_foot.txt)
set_tests_properties(walk_by_script PROPERTIES TIMEOUT 300)

# 588: panes are air for a body, 589: leaves and cloth are not.
function(world_rays name scene places)
    if(NOT IS_ABSOLUTE ${scene})
        set(scene ${models}/${scene})
    endif()
    cmake_parse_arguments(W "" "" "MISTAKES" ${ARGN})
    add_test(NAME world_rays_gpu_${name} COMMAND test_world_rays ${scene} ${places})
    foreach(mistake ${W_MISTAKES})
        add_test(NAME world_rays_gpu_${name}_break_${mistake} COMMAND test_world_rays ${scene} ${places} ${mistake})
        set_tests_properties(world_rays_gpu_${name}_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "[1-9][0-9][0-9]? wrong")
    endforeach()
    foreach(test world_rays_gpu_${name} ${W_MISTAKES})
        if(NOT TEST ${test})
            set(test world_rays_gpu_${name}_break_${test})
        endif()
        set_tests_properties(${test} PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 240 WORKING_DIRECTORY ${CMAKE_BINARY_DIR} FIXTURES_REQUIRED accel_plan)
    endforeach()
endfunction()
world_rays(lane night_alley/night_alley_walker.gltf -2,-16,2,5 MISTAKES 588 589)
world_rays(court showcase/showcase_leaves.gltf -4,-4,4,4 MISTAKES 589)
# Grass, a bush and trees that could sway (land_tests.cmake). 549: a trunk is taken for somebody who comes along.
world_rays(meadow ${wind_folder}/patch.gltf -10,-12,10,6 MISTAKES 549 589)
foreach(test world_rays_gpu_meadow world_rays_gpu_meadow_break_549 world_rays_gpu_meadow_break_589)
    set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED wind_scene)
endforeach()

# Two seconds along the lane; against the wall of the vending machine; through the cloth in the door of the bar, up its kerb and to the counter,
# where the cloth holds him up if it is hard. The numbers are those of check_walk with the same words.
vkplay_run_test(on_foot_gpu_lane CODE 0 REGEX "he stands at 0\\.1000 -?0\\.0000 1\\.897" ARGS --model ${lane} --validate --camera 0.1,1.15,4.9,0,-4 --path walk:0,1 --frames 120 --size 160x90
    --screenshot ${TEST_OUT}/on_foot_gpu_lane.png)
vkplay_run_test(on_foot_gpu_bar CODE 0 REGEX "he stands at -4\\.[12][0-9]* 0\\.11[0-9]* -5\\." ARGS --model ${lane} --camera -1,1.6,-5.46,90,0 --path walk:0,1 --frames 240 --size 160x90
    --screenshot ${TEST_OUT}/on_foot_gpu_bar.png)
vkplay_run_test(on_foot_gpu_bar_break_589 CODE 0 REGEX "he stands at -2\\." ARGS --model ${lane} --camera -1,1.6,-5.46,90,0 --path walk:0,1 --frames 240 --size 160x90 --set break=589
    --screenshot ${TEST_OUT}/on_foot_gpu_bar_break_589.png)
# With people, twice: the same walk and the same picture. --late: also if each frame is sent only when the next one is recorded.
set(on_foot_yard --model ${models}/yard/yard.gltf --set people=1 --camera 0.1,1.5,2.0,39,-14 --path walk:0.2,1,1.5 --size 320x180 --frames 90)
vkplay_run_test(on_foot_gpu_once CODE 0 REGEX "he stands at" ARGS ${on_foot_yard} --screenshot ${TEST_OUT}/on_foot_gpu_once.png)
vkplay_run_test(on_foot_gpu_again CODE 0 REGEX "he stands at" ARGS ${on_foot_yard} --screenshot ${TEST_OUT}/on_foot_gpu_again.png)
vkplay_run_test(on_foot_gpu_late CODE 0 REGEX "he stands at" ARGS ${on_foot_yard} --late --screenshot ${TEST_OUT}/on_foot_gpu_late.png)
moving_same(on_foot_gpu_again on_foot_gpu_once 0)
moving_same(on_foot_gpu_late on_foot_gpu_once 0)
# Nothing to stand on: this scene has no structures for rays.
vkplay_run_test(on_foot_needs_a_scene CODE 1 REGEX "nothing to stand on" ARGS --scene shapes --size 64x64 --path walk:0,1 --screenshot ${TEST_OUT}/on_foot_needs_a_scene.png)
foreach(test on_foot_gpu_lane on_foot_gpu_bar on_foot_gpu_bar_break_589 on_foot_gpu_once on_foot_gpu_again on_foot_gpu_late)
    set_tests_properties(${test} PROPERTIES TIMEOUT 180)
    set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED accel_plan)
endforeach()
