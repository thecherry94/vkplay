# Fog in the renderer. Included from CMakeLists.txt after the real-time paths.
# fog_on_cpu tests the shader without a GPU, against sums in small steps. Here:
# does the GPU draw the same fog, and is it connected correctly?
set(fog_on --set fog=0.15 --set fog_height=3 --set fog_forward=0.5)
set(fog_room ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf)

# The same frames of a moving camera, on the CPU and on the GPU: a room in the
# sun, and by the light of its lamp alone (panel). Without fog (clear), without
# the lamp in it (unlit), with a camera whose past is not followed (132) or
# places in the fog that are not paid for (136) it must be another picture.
set(fog_view --size 320x192 --frames 12 --path move:0.02,0,0)
set(fog_light_room --set sun_size=0.53)
set(fog_light_panel --set sun_strength=0 --set sky=0)
set(fog_wrong_room clear break_132)
set(fog_wrong_panel unlit break_136)
foreach(light room panel)
    foreach(way fog ${fog_wrong_${light}})
        set(settings ${fog_view} ${fog_light_${light}} ${fog_on})
        if(way STREQUAL "clear")
            list(APPEND settings --set fog=0)
        elseif(way STREQUAL "unlit")
            list(APPEND settings --set fog_lamps=0)
        elseif(way MATCHES "break_([0-9]+)")
            list(APPEND settings --set break=${CMAKE_MATCH_1})
        endif()
        add_test(NAME fog_cpu_${light}_${way} COMMAND realtime_on_cpu ${fog_room} ${realtime_room_pose} ${settings} --out ${TEST_OUT}/fog_cpu_${light}_${way}.pfm)
        set_tests_properties(fog_cpu_${light}_${way} PROPERTIES PROCESSORS 8 TIMEOUT 400 FIXTURES_SETUP fog_cpu_${light})
    endforeach()
    foreach(way ${fog_wrong_${light}})
        add_test(NAME fog_cpu_${light}_is_not_${way} COMMAND compare_light ${TEST_OUT}/fog_cpu_${light}_${way}.pfm ${TEST_OUT}/fog_cpu_${light}_fog.pfm
            --at-most 1.5 --mean-within 0.01)
        set_tests_properties(fog_cpu_${light}_is_not_${way} PROPERTIES FIXTURES_REQUIRED fog_cpu_${light} PASS_REGULAR_EXPRESSION "light WRONG")
    endforeach()
    vkplay_run_test(fog_gpu_${light} CODE 0 ARGS --model ${fog_room} --camera ${realtime_room_pose} --validate --set renderer=2 ${fog_view}
        ${fog_light_${light}} ${fog_on} --screenshot ${TEST_OUT}/fog_gpu_${light}.pfm)
    set_tests_properties(fog_gpu_${light} PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP fog_gpu_${light})
    add_test(NAME fog_gpu_${light}_as_on_cpu COMMAND compare_light ${TEST_OUT}/fog_gpu_${light}.pfm ${TEST_OUT}/fog_cpu_${light}_fog.pfm --at-most 1.5 --mean-within 0.01)
    set_tests_properties(fog_gpu_${light}_as_on_cpu PROPERTIES FIXTURES_REQUIRED "fog_gpu_${light};fog_cpu_${light}")
endforeach()

# Rays from groups of 32 threads find the same fog as from groups of 64, bit for
# bit. 340: half as large, but not twice as many.
foreach(case 64:0:0 32:1:0 break_340:1:340)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 small)
    list(GET case 2 mistake)
    vkplay_run_test(fog_gpu_groups_${name} CODE 0 ARGS --model ${fog_room} --camera ${realtime_room_pose} --validate --set renderer=2 --size 320x186 --frames 2
        ${fog_light_panel} ${fog_on} --set fast_groups=${small} --set break=${mistake} --screenshot ${TEST_OUT}/fog_gpu_groups_${name}.pfm)
    set_tests_properties(fog_gpu_groups_${name} PROPERTIES FIXTURES_SETUP fog_gpu_groups)
endforeach()
foreach(case 32:agree break_340:is_caught)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 end)
    add_test(NAME fog_gpu_groups_${name}_${end} COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/fog_gpu_groups_64.pfm ${TEST_OUT}/fog_gpu_groups_${name}.pfm)
    set_tests_properties(fog_gpu_groups_${name}_${end} PROPERTIES FIXTURES_REQUIRED fog_gpu_groups)
endforeach()
set_tests_properties(fog_gpu_groups_break_340_is_caught PROPERTIES WILL_FAIL ON)

set(fog_scene --scene model --validate --size 641x359)
# Switched on and off again it leaves no trace.
vkplay_run_test(fog_gpu_never CODE 0 ARGS ${fog_scene} --camera ${MODEL_POSE} --frames 8 --screenshot ${TEST_OUT}/fog_gpu_never.png)
vkplay_run_test(fog_gpu_was_on CODE 0 ARGS ${fog_scene} --camera ${MODEL_POSE} --frames 8 --set fog=0.1@2 --set fog=0@6
    --screenshot ${TEST_OUT}/fog_gpu_was_on.png)
add_test(NAME fog_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/fog_gpu_was_on.png ${TEST_OUT}/fog_gpu_never.png)
set_tests_properties(fog_gpu_never fog_gpu_was_on PROPERTIES FIXTURES_SETUP fog_gpu_trace)
set_tests_properties(fog_gpu_leaves_no_trace PROPERTIES FIXTURES_REQUIRED fog_gpu_trace)

# After a cut the fog is that of a fresh start, bit for bit; not if it is not
# told (135).
vkplay_run_test(fog_gpu_cut_fresh CODE 0 ARGS ${fog_scene} --camera 0,1.5,7,0,0 --frames 1 ${fog_on} --screenshot ${TEST_OUT}/fog_gpu_cut_fresh.png)
foreach(mistake 0 135)
    set(name fog_gpu_cut_${mistake})
    vkplay_run_test(${name} CODE 0 ARGS ${fog_scene} --camera 0,1.5,7,10,0 --path cut:7,0,1.5,7,0,0 --frames 8 ${fog_on}
        --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
    add_test(NAME ${name}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png ${TEST_OUT}/fog_gpu_cut_fresh.png)
    set_tests_properties(${name} fog_gpu_cut_fresh PROPERTIES FIXTURES_SETUP fog_gpu_cut)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED fog_gpu_cut)
endforeach()
set_tests_properties(fog_gpu_cut_135_content PROPERTIES WILL_FAIL ON)

# Before an upscaler, by night, and through every resize.
foreach(renderer 0 2)
    vkplay_run_test(fog_gpu_selftest_${renderer} CODE 0 ARGS --scene model --validate --selftest --set renderer=${renderer} --set upscaler=1 --set scale=0.6
        --set night=1 --set moon=1 ${fog_on})
    set_tests_properties(fog_gpu_selftest_${renderer} PROPERTIES RUN_SERIAL ON)
endforeach()
