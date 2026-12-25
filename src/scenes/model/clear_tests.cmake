# Clear bodies, solid glass and water, in real time. How right the reference path tracers are about them is asked in
# reference_tests.cmake (mistakes 500 to 503) and by reference_exact_clear_*; the arithmetic of the
# water by water_on_cpu (504 to 507, 513, 514).
#
# bottles.gltf: a ball, a tumbler, a block of green glass, and a tank with water that nobody has told of waves.
# pool/pool.gltf: a pool with squares on its ground, half in the shadow of a board.
set(clear_room ${REFERENCE_MODELS}/bottles.gltf)
set(clear_pose 0.1,1.35,2.45,3,-24)
set(pool_file ${CMAKE_SOURCE_DIR}/assets/models/pool/pool.gltf)
set(pool_pose 0.15,1.35,1.25,4,-52)
set(pool_sun --set sun_azimuth=70 --set sun_elevation=55 --set time=2)

# book-begin: clear-mean
# The mean of many frames without a filter, against the reference. It cannot be the same: real glass gathers light on the table
# behind it, ours lets it pass as if it were not there. So the limits are what was seen, and a little.
# Seen by the lamp: 9.9 of 255. Mistakes: 500 (not bent) 13.5, 501 (no tint) 13.8, 509 (what the
# face mirrors is added, and nothing taken away) 10.4.
foreach(mistake 0 500 501 509)
    set(test clear_cpu_mean_${mistake})
    add_test(NAME ${test} COMMAND realtime_on_cpu ${clear_room} ${clear_pose} --size ${REFERENCE_SIZE} --frames 200 --exact 1 --set sun_strength=0 --set sky=0
        --set exposure=1.5 --set rt_sum=1 --set rt_bounces=16 --set break=${mistake} --truth 1 --truth-file ${REFERENCE_PICTURES}/bottles_night.pfm --at-most 10.2)
    set_tests_properties(${test} PROPERTIES PROCESSORS 8 TIMEOUT 900)
    if(mistake)
        set_tests_properties(${test} PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
    endif()
endforeach()
# book-end: clear-mean

# A clear body behind a window pane: there both want the same images. The red box of glass.gltf becomes one; two panes
# stand before it, which the reference takes for rough and real time for smooth. Seen: 10.5 of 255. 195: what a pane mirrors is
# added, and nothing taken from behind it: 20.0.
set(clear_behind ${TEST_OUT}/clear_behind_pane.gltf)
file(READ ${REFERENCE_MODELS}/glass.gltf clear_file)
string(JSON clear_file SET "${clear_file}" materials 4 "{\"pbrMetallicRoughness\": {\"metallicFactor\": 0, \"roughnessFactor\": 0}, \"extensions\": {\"KHR_materials_transmission\": {\"transmissionFactor\": 1}, \"KHR_materials_volume\": {\"thicknessFactor\": 1, \"attenuationDistance\": 0.01, \"attenuationColor\": [0.99, 0.95, 0.93]}}}")
file(WRITE ${clear_behind} "${clear_file}")
set(clear_behind_view 0.75,0.85,1.6,4,-14)
add_test(NAME clear_cpu_behind_truth COMMAND path_on_cpu ${clear_behind} ${clear_behind_view} ${TEST_OUT}/clear_behind_truth.pfm --size 96x96 --set samples=1024 --set bounces=8)
set_tests_properties(clear_cpu_behind_truth PROPERTIES FIXTURES_SETUP clear_cpu_behind PROCESSORS 6 TIMEOUT 300)
foreach(mistake 0 195)
    set(test clear_cpu_behind_${mistake})
    add_test(NAME ${test} COMMAND realtime_on_cpu ${clear_behind} ${clear_behind_view} --size 96x96 --frames 200 --exact 1 --set rt_sum=1 --set rt_bounces=8 --set break=${mistake}
        --truth 1 --truth-file ${TEST_OUT}/clear_behind_truth.pfm --at-most 11.5)
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED clear_cpu_behind PROCESSORS 6 TIMEOUT 300)
endforeach()
set_tests_properties(clear_cpu_behind_195 PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")

# book-begin: pool-mean
# The pool, whose sun both path tracers know in the same way (on the processor without the pattern
# of the waves). Seen: 3.6 of 255. Mistakes: 506 (the sun is not bent) 5.8, 507 (nor weakened) 5.0, 508 (nothing throws a
# shadow into the water) 6.3. From close above the water, where it mirrors more, 2.6; 509 (what it mirrors is added,
# and nothing taken away) 3.9, 510 (the light of the picture that was chosen is not weighted for the other) 3.4.
add_test(NAME pool_cpu_truth COMMAND path_on_cpu ${pool_file} ${pool_pose} ${TEST_OUT}/pool_cpu_truth.pfm --size 128x80 --set samples=1024 --set bounces=8 --set sun_size=0.53 ${pool_sun})
set_tests_properties(pool_cpu_truth PROPERTIES FIXTURES_SETUP pool_cpu_truth PROCESSORS 6 TIMEOUT 300)
foreach(mistake 0 506 507 508)
    set(test pool_cpu_mean_${mistake})
    add_test(NAME ${test} COMMAND realtime_on_cpu ${pool_file} ${pool_pose} --size 128x80 --frames 256 --exact 1 --set sun_size=0.53 ${pool_sun}
        --set rt_sum=1 --set rt_bounces=8 --set break=${mistake} --truth 1 --truth-file ${TEST_OUT}/pool_cpu_truth.pfm --at-most 4.3)
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED pool_cpu_truth PROCESSORS 6 TIMEOUT 300)
    if(mistake)
        set_tests_properties(${test} PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
    endif()
endforeach()
set(pool_low 0.1,0.42,1.35,3,-14)
add_test(NAME pool_cpu_low_truth COMMAND path_on_cpu ${pool_file} ${pool_low} ${TEST_OUT}/pool_cpu_low_truth.pfm --size 128x80 --set samples=1024 --set bounces=8 --set sun_size=0.53 ${pool_sun})
set_tests_properties(pool_cpu_low_truth PROPERTIES FIXTURES_SETUP pool_cpu_low_truth PROCESSORS 6 TIMEOUT 300)
foreach(mistake 0 509 510)
    set(test pool_cpu_low_${mistake})
    add_test(NAME ${test} COMMAND realtime_on_cpu ${pool_file} ${pool_low} --size 128x80 --frames 256 --exact 1 --set sun_size=0.53 ${pool_sun}
        --set rt_sum=1 --set rt_bounces=8 --set break=${mistake} --truth 1 --truth-file ${TEST_OUT}/pool_cpu_low_truth.pfm --at-most 3)
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED pool_cpu_low_truth PROCESSORS 6 TIMEOUT 300)
    if(mistake)
        set_tests_properties(${test} PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
    endif()
endforeach()
# book-end: pool-mean

# ---- The renderer --------------------------------------------------------------
set(clear_scene --model ${clear_room} --camera ${clear_pose} --validate)
set(pool_scene --model ${pool_file} --camera ${pool_pose} --validate)
vkplay_run_test(clear_gpu_plates CODE 0 ARGS ${clear_scene} --size 64x64 --screenshot ${TEST_OUT}/clear_gpu_plates.png)
vkplay_run_test(clear_gpu_small CODE 0 ARGS ${clear_scene} --size 64x64 --set renderer=2 --screenshot ${TEST_OUT}/clear_gpu_small.png)

# The same picture as on the CPU, noise included, before and after our filter.
foreach(case one:0:1 filtered:1:12)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 denoise)
    list(GET case 2 frames)
    set(arguments --size 160x96 --frames ${frames} --path move:0.02,0,0 --set denoise=${denoise} --set sun_size=0.53)
    set(file ${TEST_OUT}/clear_signals_${name})
    add_test(NAME clear_cpu_signals_${name} COMMAND realtime_on_cpu ${clear_room} ${clear_pose} ${arguments} --out ${file}_cpu.pfm)
    add_test(NAME clear_cpu_signals_other_${name} COMMAND realtime_on_cpu ${clear_room} ${clear_pose} ${arguments} --set seed=5 --out ${file}_other.pfm)
    vkplay_run_test(clear_gpu_signals_${name} CODE 0 ARGS ${clear_scene} --set renderer=2 ${arguments} --screenshot ${file}_gpu.pfm)
    set_tests_properties(clear_cpu_signals_${name} clear_cpu_signals_other_${name} clear_gpu_signals_${name} PROPERTIES FIXTURES_SETUP clear_signals_${name} TIMEOUT 300)
    add_test(NAME clear_gpu_signals_${name}_as_on_cpu COMMAND compare_light ${file}_gpu.pfm ${file}_cpu.pfm --better-than ${file}_other.pfm 0.5 --mean-within 0.01)
    set_tests_properties(clear_gpu_signals_${name}_as_on_cpu PROPERTIES FIXTURES_REQUIRED clear_signals_${name})
endforeach()

# book-begin: pool-pattern
# The sun's pattern on the ground, end to end. Once nobody helps: paths leave the water by chance in the
# direction of a sun four degrees wide, bent by the waves, and most miss it. Once the shader asks the pattern.
# Seen: 3.7 of 255, most of it the noise of chance, and the mean light the same to 0.06 %. 505, light is not gathered: 5.3.
# (514, shadows with the edges of still water, does not show below so wide a sun: water_on_cpu.)
set(pool_light ${pool_scene} --size 128x80 --set renderer=1 --set bounces=2 --set sky=0 --set sun_size=4 ${pool_sun} --set lights=0)
vkplay_run_test(pool_gpu_by_chance CODE 0 ARGS ${pool_light} --set sun_by_chance=1 --set samples=65536 --screenshot ${TEST_OUT}/pool_gpu_by_chance.pfm)
set_tests_properties(pool_gpu_by_chance PROPERTIES FIXTURES_SETUP pool_gpu_by_chance RUN_SERIAL ON TIMEOUT 180)
foreach(way 0 505 fast)
    set(test pool_gpu_pattern_${way})
    set(how --set break=${way})
    if(way STREQUAL "fast")
        set(how --set fast=1)
    endif()
    vkplay_run_test(${test} CODE 0 ARGS ${pool_light} --set samples=4096 ${how} --screenshot ${TEST_OUT}/${test}.pfm)
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} RUN_SERIAL ON TIMEOUT 120)
    add_test(NAME ${test}_is_right COMMAND compare_light ${TEST_OUT}/${test}.pfm ${TEST_OUT}/pool_gpu_by_chance.pfm --at-most 4.5 --mean-within 0.01)
    set_tests_properties(${test}_is_right PROPERTIES FIXTURES_REQUIRED "${test};pool_gpu_by_chance")
endforeach()
set_tests_properties(pool_gpu_pattern_505_is_right PROPERTIES WILL_FAIL ON)
# book-end: pool-pattern

# Two programs share the pixels of glass and water: one for the pool, one for all else. Each pixel must belong to one of them,
# also in the joints between the tiles of the court, where the water reaches a little further than the walls. 515: they ask
# where it is, and not of what material: 39 pixels of this picture are lit by nobody.
set(pool_owner --model ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf --camera 0.7,1.55,3.1,8,-42 --size 960x540 --frames 1
    --set renderer=2 --set rt_sum=1 --set samples=1 --set time=3 --set sun_azimuth=62 --set sun_elevation=60 --set exposure=1.5)
foreach(mistake 0 515)
    set(test pool_gpu_owner_${mistake})
    vkplay_run_test(${test} CODE 0 ARGS ${pool_owner} --set break=${mistake} --screenshot ${TEST_OUT}/${test}.pfm)
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} RUN_SERIAL ON TIMEOUT 120)
    add_test(NAME ${test}_is_somebody COMMAND compare_light ${TEST_OUT}/${test}.pfm ${TEST_OUT}/pool_gpu_owner_0.pfm)
    set_tests_properties(${test}_is_somebody PROPERTIES FIXTURES_REQUIRED "${test};pool_gpu_owner_0")
endforeach()
set_tests_properties(pool_gpu_owner_515_is_somebody PROPERTIES PASS_REGULAR_EXPRESSION "pixels with light below 0")

# While the waves run, the reference cannot add anything up. It says so.
vkplay_run_test(pool_gpu_running CODE 0 REGEX "water moves, so the reference starts again" ARGS ${pool_scene} --size 160x96 --frames 3 --set renderer=1 --screenshot ${TEST_OUT}/pool_gpu_running.png)

# Every upscaler, and every resize.
set(clear_walk ${clear_scene} --size 640x360 --frames 16 --path move:0.02,0,0 --set renderer=2)
vkplay_run_test(clear_gpu_taa CODE 0 ARGS ${clear_walk} --set upscaler=1 --set scale=0.5 --screenshot ${TEST_OUT}/clear_gpu_taa.png)
vkplay_run_test(pool_gpu_waiting CODE 0 ARGS ${pool_scene} --validate-shaders --size 320x180 --frames 6 --set renderer=2 --screenshot ${TEST_OUT}/pool_gpu_waiting.png)
vkplay_run_test(clear_gpu_selftest CODE 0 ARGS --scene model --model ${clear_room} --validate --selftest --set renderer=2 --set upscaler=1 --set scale=0.6)
set_tests_properties(clear_gpu_selftest PROPERTIES RUN_SERIAL ON)
if(VKPLAY_DLSS_RR)
    # book-begin: pool-guides
    # The ground of the pool while one walks past it. The last picture is held against the same view held still for as long.
    # Told how the ground moves behind the water the network keeps its squares sharp; told that it moves like the surface (511), or as
    # if seen through air (512), it smears them. Seen: 1.32 of 255, 1.63 and 1.70.
    set(pool_walk ${pool_scene} --size 1280x720 --set renderer=2 --set upscaler=3 --set quality=3 --set waves=0 --set sun_size=0.53 ${pool_sun} --frames 60)
    vkplay_run_test(pool_gpu_still CODE 0 ARGS ${pool_walk} --camera 0.74,1.35,1.25,4,-52 --screenshot ${TEST_OUT}/pool_gpu_still.pfm)
    set_tests_properties(pool_gpu_still PROPERTIES FIXTURES_SETUP pool_gpu_still RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    foreach(mistake 0 511 512)
        set(test pool_gpu_walk_${mistake})
        vkplay_run_test(${test} CODE 0 ARGS ${pool_walk} --path move:0.01,0,0 --set break=${mistake} --screenshot ${TEST_OUT}/${test}.pfm)
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} RUN_SERIAL ON LABELS dlss TIMEOUT 120)
        add_test(NAME ${test}_is_sharp COMMAND compare_light ${TEST_OUT}/${test}.pfm ${TEST_OUT}/pool_gpu_still.pfm --at-most 1.48)
        set_tests_properties(${test}_is_sharp PROPERTIES FIXTURES_REQUIRED "${test};pool_gpu_still")
    endforeach()
    set_tests_properties(pool_gpu_walk_511_is_sharp pool_gpu_walk_512_is_sharp PROPERTIES WILL_FAIL ON)
    # book-end: pool-guides
endif()
