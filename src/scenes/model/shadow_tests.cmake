# The renderer's shadows, judged by arithmetic (check_shadows.cpp), from the
# poses in shadow_poses.cmake. Included from CMakeLists.txt.
#
# View 7 shows how much of the sun reaches each pixel, without lighting:
# white 255, black 0 (also for surfaces turned away from the sun), sky 128 as
# stored. Tone mapper 2 is "none".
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
             --set view=7 --set tonemapper=2 --screenshot ${file} ${ARGN})
    add_test(NAME shadow_${name}_content COMMAND check_shadows ${file} ${camera} ${judge_options})
    set_tests_properties(shadow_${name} PROPERTIES FIXTURES_SETUP shadow_${name})
    set_tests_properties(shadow_${name}_content PROPERTIES FIXTURES_REQUIRED shadow_${name})
endfunction()
foreach(name ${SHADOW_POSES} soft)
    shadow_test(${name})
endforeach()
