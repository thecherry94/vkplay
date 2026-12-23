# Rain in the renderer. Included from CMakeLists.txt after steam_tests.cmake.
# rain_map and rain_on_cpu test where it falls and every single drop without a
# GPU. Here: does the GPU draw the same rain, and is it connected correctly?
#
# The lamps of the references stand under the open sky, by day and by their own
# light. Without rain (dry), falling through roofs (200) or standing still (201)
# it must be another picture.
set(rain_yard ${REFERENCE_MODELS}/lamps.gltf)
set(rain_view --size 320x320 --frames 10 --set time=3 --set rain=1)
set(rain_pose 0.3,1.15,2.6,6,-12)
set(rain_light_day --set sun_size=0.53)
set(rain_light_lamps --set sun_strength=0 --set sky=0)
set(rain_wrong_day dry break_200)
set(rain_wrong_lamps dry break_201)
foreach(light day lamps)
    foreach(way rain ${rain_wrong_${light}})
        set(settings ${rain_view} ${rain_light_${light}})
        if(way STREQUAL "dry")
            list(APPEND settings --set rain=0)
        elseif(way MATCHES "break_([0-9]+)")
            list(APPEND settings --set break=${CMAKE_MATCH_1})
        endif()
        add_test(NAME rain_cpu_${light}_${way} COMMAND realtime_on_cpu ${rain_yard} ${rain_pose} ${settings} --out ${TEST_OUT}/rain_cpu_${light}_${way}.pfm)
        set_tests_properties(rain_cpu_${light}_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP rain_cpu_${light})
    endforeach()
    foreach(way ${rain_wrong_${light}})
        add_test(NAME rain_cpu_${light}_is_not_${way} COMMAND compare_light ${TEST_OUT}/rain_cpu_${light}_${way}.pfm ${TEST_OUT}/rain_cpu_${light}_rain.pfm --at-most 1)
        set_tests_properties(rain_cpu_${light}_is_not_${way} PROPERTIES FIXTURES_REQUIRED rain_cpu_${light} PASS_REGULAR_EXPRESSION "light WRONG")
    endforeach()
    vkplay_run_test(rain_gpu_${light} CODE 0 ARGS --model ${rain_yard} --camera ${rain_pose} --validate --set renderer=2 ${rain_view} ${rain_light_${light}}
        --screenshot ${TEST_OUT}/rain_gpu_${light}.pfm)
    set_tests_properties(rain_gpu_${light} PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP rain_gpu_${light})
    add_test(NAME rain_gpu_${light}_as_on_cpu COMMAND compare_light ${TEST_OUT}/rain_gpu_${light}.pfm ${TEST_OUT}/rain_cpu_${light}_rain.pfm --at-most 1.5 --mean-within 0.01)
    set_tests_properties(rain_gpu_${light}_as_on_cpu PROPERTIES FIXTURES_REQUIRED "rain_gpu_${light};rain_cpu_${light}")
endforeach()

# Switched on and off again it leaves no trace.
set(rain_scene --scene model --validate --size 641x359 --frames 8 --camera ${MODEL_POSE})
vkplay_run_test(rain_gpu_never CODE 0 ARGS ${rain_scene} --screenshot ${TEST_OUT}/rain_gpu_never.png)
vkplay_run_test(rain_gpu_was_on CODE 0 ARGS ${rain_scene} --set rain=1@2 --set rain=0@6 --screenshot ${TEST_OUT}/rain_gpu_was_on.png)
add_test(NAME rain_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/rain_gpu_was_on.png ${TEST_OUT}/rain_gpu_never.png)
set_tests_properties(rain_gpu_never rain_gpu_was_on PROPERTIES FIXTURES_SETUP rain_gpu_trace)
set_tests_properties(rain_gpu_leaves_no_trace PROPERTIES FIXTURES_REQUIRED rain_gpu_trace)

# After an upscaler, and through every resize.
vkplay_run_test(rain_gpu_selftest CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf --validate --selftest --set renderer=2 --set upscaler=1 --set scale=0.6 --set rain=1 --set steam=1)
set_tests_properties(rain_gpu_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 180)
