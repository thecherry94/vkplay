# The G-buffer by one ray per pixel (gbuffer_rays.h, traced.slang) against the
# triangles drawn. Included from CMakeLists.txt after path_tests.cmake.

# What is known about the test scene holds for both ways.
foreach(case lit:0:0 color:1:2 normals:2:2 roughness:3:2 metallic:4:2 geometric:6:2)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 mode)
    list(GET case 1 view)
    list(GET case 2 tonemapper)
    model_test(view_rays_${mode} ${mode} --set view_rays=1 --set view=${view} --set tonemapper=${tonemapper})
endforeach()

# view_rays(<name> <pixels in 100 that may differ> <model> <camera> [name=value ...])
# The same picture both ways: its colours, which hang on the finest details of a
# texture, and its normals. Seen on both kinds of driver: less than half of what is allowed.
function(view_rays name allowed model camera)
    set(settings "")
    foreach(setting ${ARGN})
        list(APPEND settings --set ${setting})
    endforeach()
    foreach(view 1 2)
        foreach(rays 0 1)
            set(test view_rays_${name}_${view}_${rays})
            vkplay_run_test(${test} CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/${model}.gltf --camera ${camera} --validate --size 640x360
                --set tonemapper=2 --set view=${view} --set view_rays=${rays} ${settings} --screenshot ${TEST_OUT}/${test}.png)
            set_tests_properties(${test} PROPERTIES FIXTURES_SETUP view_rays_${name}_${view} TIMEOUT 120)
        endforeach()
        add_test(NAME view_rays_${name}_${view}_agree COMMAND check_path surfaces ${TEST_OUT}/view_rays_${name}_${view}_1.png ${TEST_OUT}/view_rays_${name}_${view}_0.png ${allowed})
        set_tests_properties(view_rays_${name}_${view}_agree PROPERTIES FIXTURES_REQUIRED view_rays_${name}_${view} PASS_REGULAR_EXPRESSION "pictures ok")
    endforeach()
endfunction()
view_rays(objects 0.5 test_scene 0,1.5,7,0,0)
view_rays(below 0.5 test_scene 0,-1.5,5,0,20)               # through the ground, which has no back
view_rays(moving 1.5 moving_scene 0.3,1.3,0.6,0,-6 time=1.3)
view_rays(bent 2 skin_scene 0,1.3,0.9,0,-6 time=0.7)
view_rays(leaves 14 showcase/showcase 4.2,1.65,3.75,50,-3)  # holes, and floors seen at a slant
view_rays(plates 0.5 reference/panes 0.3,1.25,2.7,6,-14)    # where light is not traced, panes are plates
view_rays(wet 8 night_alley/night_alley_walker 0.1,1.15,4.9,0,-4 time=5 rain=1)

# Mistakes: textures as fine as they are, however far away (364); the backs of
# things that have one side only (365); colours stored without the steps of sRGB (942).
foreach(case leaves:364:showcase/showcase:4.2,1.65,3.75,50,-3 below:365:test_scene:0,-1.5,5,0,20 objects:942:test_scene:0,1.5,7,0,0)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 mistake)
    list(GET case 2 model)
    list(GET case 3 camera)
    set(test view_rays_break_${mistake})
    vkplay_run_test(${test} CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/${model}.gltf --camera ${camera} --size 640x360
        --set tonemapper=2 --set view=1 --set view_rays=1 --set break=${mistake} --screenshot ${TEST_OUT}/${test}.png)
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} TIMEOUT 120)
    add_test(NAME ${test}_is_caught COMMAND check_path surfaces ${TEST_OUT}/${test}.png ${TEST_OUT}/view_rays_${name}_1_0.png 14)
    set_tests_properties(${test}_is_caught PROPERTIES FIXTURES_REQUIRED "${test};view_rays_${name}_1" PASS_REGULAR_EXPRESSION "pictures WRONG")
endforeach()

# How much there is to draw decides, if nobody says anything.
vkplay_run_test(view_rays_for_many CODE 0 REGEX "view rays look for the surfaces of 1700 objects" ARGS --scene model --set copies=100 --size 160x96 --frames 1
    --screenshot ${TEST_OUT}/view_rays_for_many.png)
vkplay_run_test(view_rays_not_for_few CODE 0 REGEX "drawing [0-9]+ of 17 objects" WITHOUT "view rays" ARGS --scene model --size 160x96 --frames 1
    --screenshot ${TEST_OUT}/view_rays_not_for_few.png)
