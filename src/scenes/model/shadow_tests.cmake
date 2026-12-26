# The renderer's shadows, judged by arithmetic (check_shadows.cpp), from the
# poses in shadow_poses.cmake. Included from CMakeLists.txt.
#
# View 7 shows how much of the sun reaches each pixel, without lighting:
# white 255, black 0 (also for surfaces turned away from the sun), sky 128 as
# stored. Tone mapper 2 is "none".
#
# The checker takes the ball in this scene for what its triangles are, and round=0 makes the renderer do so too (round_tests.cmake asks
# about round things).
function(shadow_test name)
    string(REGEX MATCH "^([a-z]+):(.+)$" ignored ${SHADOW_${name}})
    set(mode ${CMAKE_MATCH_1})
    set(camera ${CMAKE_MATCH_2})
    set(judge_options --mode ${mode})
    if(mode STREQUAL "soft")
        # A sun of 4 degrees: a wide half-shadow, so few rays are enough.
        list(APPEND judge_options --sun-size 4)
        list(APPEND ARGN --set sun_size=4 --set shadow_rays=64)
    endif()
    set(file ${TEST_OUT}/shadow_${name}.png)
    vkplay_run_test(shadow_${name} CODE 0
        ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/shadow_scene.gltf --validate --camera ${camera}
             --set view=7 --set tonemapper=2 --set round=0 --screenshot ${file} ${ARGN})
    add_test(NAME shadow_${name}_content COMMAND check_shadows ${file} ${camera} ${judge_options})
    set_tests_properties(shadow_${name} PROPERTIES FIXTURES_SETUP shadow_${name})
    set_tests_properties(shadow_${name}_content PROPERTIES FIXTURES_REQUIRED shadow_${name})
endfunction()
foreach(name ${SHADOW_POSES} soft)
    shadow_test(${name})
endforeach()

# The rays themselves, in the same scene: what they hit must be what the
# rasterizer drew.
foreach(name wide sheets holes)
    string(REGEX MATCH "^([a-z]+):(.+)$" ignored ${SHADOW_${name}})
    set(camera ${CMAKE_MATCH_2})
    set(file ${TEST_OUT}/rays_${name}.png)
    vkplay_run_test(rays_${name} CODE 0
        ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/shadow_scene.gltf --validate --camera ${camera}
             --set view=8 --set tonemapper=2 --screenshot ${file})
    add_test(NAME rays_${name}_content COMMAND check_model ${file} ${camera} rays)
    set_tests_properties(rays_${name} PROPERTIES FIXTURES_SETUP rays_${name})
    set_tests_properties(rays_${name}_content PROPERTIES FIXTURES_REQUIRED rays_${name})
endforeach()

# Deliberate mistakes in the renderer (lighting.slang), each from the pose
# where it shows most: the checker must refuse every one. (8, no offset: from
# close by it is a matter of rounding whether any ray hits its own surface;
# from 30 m a third of the picture is wrong.) None of them makes
# the GPU read anything invalid.
foreach(case "10;wide" "1;wide" "2;box" "3;shelf" "4;shelf" "5;shelf" "6;room" "7;room" "8;middle" "9;soft")
    list(GET case 0 mistake)
    list(GET case 1 name)
    string(REGEX MATCH "^([a-z]+):(.+)$" ignored ${SHADOW_${name}})
    set(mode ${CMAKE_MATCH_1})
    set(camera ${CMAKE_MATCH_2})
    set(judge --mode ${mode})
    set(more "")
    if(mode STREQUAL "soft")
        list(APPEND judge --sun-size 4)
        set(more --set sun_size=4 --set shadow_rays=64)
    endif()
    set(file ${TEST_OUT}/break_${mistake}.png)
    vkplay_run_test(break_${mistake} CODE 0
        ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/shadow_scene.gltf --validate --camera ${camera}
             --set view=7 --set tonemapper=2 --set round=0 --set break=${mistake} ${more} --screenshot ${file})
    add_test(NAME break_${mistake}_is_caught COMMAND check_shadows ${file} ${camera} ${judge})
    set_tests_properties(break_${mistake} PROPERTIES FIXTURES_SETUP break_${mistake})
    set_tests_properties(break_${mistake}_is_caught PROPERTIES FIXTURES_REQUIRED break_${mistake}
        PASS_REGULAR_EXPRESSION "shadows WRONG")   # refused for being wrong, not for being unreadable
endforeach()

# The lit picture uses what view 7 shows.
string(REGEX MATCH "^([a-z]+):(.+)$" ignored ${SHADOW_wide})
set(camera ${CMAKE_MATCH_2})
foreach(case "lit;3" "sunless;0")
    list(GET case 0 name)
    list(GET case 1 strength)
    vkplay_run_test(shade_${name} CODE 0
        ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/shadow_scene.gltf --validate --camera ${camera}
             --set sun_strength=${strength} --set tonemapper=2 --set round=0 --screenshot ${TEST_OUT}/shade_${name}.png)
    set_tests_properties(shade_${name} PROPERTIES FIXTURES_SETUP shade)
endforeach()
add_test(NAME shade_uses_the_shadows COMMAND check_model ${TEST_OUT}/shade_lit.png ${camera} shade
    ${TEST_OUT}/shade_sunless.png ${TEST_OUT}/shadow_wide.png)
set_tests_properties(shade_uses_the_shadows PROPERTIES FIXTURES_REQUIRED "shade;shadow_wide")
