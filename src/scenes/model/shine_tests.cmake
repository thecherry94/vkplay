# The shine of curved things, spread over the pixel (spread.slang). Included from CMakeLists.txt.

# 27 eyes, a few pixels wide, and small strong lamps behind the camera (eyes.gltf). As painted, a lamp flashes now in one of them, now in another. Spread,
# each has its small lights in every frame, and together they are as bright.
add_executable(check_flashes check_flashes.cpp)
target_link_libraries(check_flashes PRIVATE vkplay_base)
set(shine_eyes --model ${CMAKE_SOURCE_DIR}/assets/models/reference/eyes.gltf --camera 0,0,0,0,0 --size 320x180 --validate --set tonemapper=2 --set sky=0 --set sun_strength=0)
foreach(spread 0 1)
    vkplay_run_test(shine_gpu_eyes_${spread} CODE 0 ARGS ${shine_eyes} --set renderer=2 --set upscaler=1 --set scale=1 --set shine_spread=${spread} --frames 48 --record 24
        --screenshot ${TEST_OUT}/shine_gpu_eyes_${spread}.png)
    set_tests_properties(shine_gpu_eyes_${spread} PROPERTIES FIXTURES_SETUP shine_gpu_eyes RUN_SERIAL ON TIMEOUT 120)
endforeach()
add_test(NAME shine_gpu_calm COMMAND check_flashes ${TEST_OUT}/shine_gpu_eyes_0 ${TEST_OUT}/shine_gpu_eyes_1 24 47 0.4 28 38 73 62)
add_test(NAME shine_gpu_not_calm_without COMMAND check_flashes ${TEST_OUT}/shine_gpu_eyes_0 ${TEST_OUT}/shine_gpu_eyes_0 24 47 0.4 28 38 73 62)
set_tests_properties(shine_gpu_not_calm_without PROPERTIES PASS_REGULAR_EXPRESSION "film WRONG")
set_tests_properties(shine_gpu_calm shine_gpu_not_calm_without PROPERTIES FIXTURES_REQUIRED shine_gpu_eyes)

# Drawn or found by rays, an eye looks equally rough: the slopes of its normal are found in two ways. And rougher than it is painted.
foreach(case 0:1 1:1 1:0)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 rays)
    list(GET case 1 spread)
    set(test shine_gpu_rough_${rays}_${spread})
    vkplay_run_test(${test} CODE 0 ARGS ${shine_eyes} --set view=3 --set view_rays=${rays} --set shine_spread=${spread} --screenshot ${TEST_OUT}/${test}.png)
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP shine_gpu_rough TIMEOUT 120)
endforeach()
add_test(NAME shine_gpu_rough_agree COMMAND check_path surfaces ${TEST_OUT}/shine_gpu_rough_1_1.png ${TEST_OUT}/shine_gpu_rough_0_1.png 0.3)
add_test(NAME shine_gpu_rough_differs COMMAND check_path surfaces ${TEST_OUT}/shine_gpu_rough_1_1.png ${TEST_OUT}/shine_gpu_rough_1_0.png 0.9)
set_tests_properties(shine_gpu_rough_agree PROPERTIES PASS_REGULAR_EXPRESSION "pictures ok")
set_tests_properties(shine_gpu_rough_differs PROPERTIES PASS_REGULAR_EXPRESSION "pictures WRONG")
set_tests_properties(shine_gpu_rough_agree shine_gpu_rough_differs PROPERTIES FIXTURES_REQUIRED shine_gpu_rough)

# What is flat stays as it was, to the last bit: a mirror and puddles, seen by the same paths.
foreach(case mirror:0,1.2,3,0,-12 puddles:0,1.2,3,0,-25)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 camera)
    foreach(spread 0 1)
        set(test shine_gpu_${name}_${spread})
        vkplay_run_test(${test} CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/reference/${name}.gltf --camera ${camera} --size 320x180 --set renderer=2 --set upscaler=1
            --set shine_spread=${spread} --frames 8 --screenshot ${TEST_OUT}/${test}.png)
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP shine_gpu_${name})
    endforeach()
    add_test(NAME shine_gpu_${name}_is_left_alone COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/shine_gpu_${name}_0.png ${TEST_OUT}/shine_gpu_${name}_1.png)
    set_tests_properties(shine_gpu_${name}_is_left_alone PROPERTIES FIXTURES_REQUIRED shine_gpu_${name})
endforeach()
