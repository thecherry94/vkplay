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
    # By the light of lamps: 1.48 from nine pixels at the edge of a lamp, which the rasterizer and the CPU's rays divide
    # differently, and 1.64 with everything wet: whether a pixel meets a drop is yes or no, and at a drop's
    # rim the last digit decides. The mean light agrees within 0.07 %.
    add_test(NAME rain_gpu_${light}_as_on_cpu COMMAND compare_light ${TEST_OUT}/rain_gpu_${light}.pfm ${TEST_OUT}/rain_cpu_${light}_rain.pfm --at-most 1.8 --mean-within 0.01)
    set_tests_properties(rain_gpu_${light}_as_on_cpu PROPERTIES FIXTURES_REQUIRED "rain_gpu_${light};rain_cpu_${light}")
endforeach()

# Rings on water: a level mirror under the sky, before coloured boards. The
# reference and the real-time paths must show the same ones; level water (dry)
# or rings of another moment (204) are far off. In real time a ring that is
# finer than a pixel fades, which costs some of the 3.1.
set(rings_pond ${REFERENCE_MODELS}/mirror.gltf)
set(rings_pose 0,1.2,1.2,0,-35)
set(rings_view --size 512x512 --set time=3 --set sun_strength=0 --set rings=1)
foreach(way rain dry break_204)
    set(settings --set rain=1)
    if(way STREQUAL "dry")
        set(settings --set rain=0)
    elseif(way STREQUAL "break_204")
        set(settings --set rain=1 --set break=204)
    endif()
    add_test(NAME rings_cpu_reference_${way} COMMAND path_on_cpu ${rings_pond} ${rings_pose} ${TEST_OUT}/rings_cpu_reference_${way}.pfm ${rings_view}
        --set samples=16 --set bounces=4 ${settings})
    set_tests_properties(rings_cpu_reference_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP rings_cpu)
endforeach()
add_test(NAME rings_cpu_realtime COMMAND realtime_on_cpu ${rings_pond} ${rings_pose} ${rings_view} --set rain=1 --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --exact 1
    --frames 16 --out ${TEST_OUT}/rings_cpu_realtime.pfm)
set_tests_properties(rings_cpu_realtime PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP rings_cpu)
add_test(NAME rings_cpu_realtime_is_right COMMAND compare_light ${TEST_OUT}/rings_cpu_realtime.pfm ${TEST_OUT}/rings_cpu_reference_rain.pfm --at-most 3.1 --mean-within 0.005)
set_tests_properties(rings_cpu_realtime_is_right PROPERTIES FIXTURES_REQUIRED rings_cpu)
foreach(way dry break_204)
    add_test(NAME rings_cpu_is_not_${way} COMMAND compare_light ${TEST_OUT}/rings_cpu_reference_${way}.pfm ${TEST_OUT}/rings_cpu_reference_rain.pfm --at-most 3.3)
    set_tests_properties(rings_cpu_is_not_${way} PROPERTIES FIXTURES_REQUIRED rings_cpu PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()
# While the rings spread, with our filter and its soft mirrors. As a matter of
# the surfaces (rings=2): as sharp as in the reference, not taken apart by
# neighbours who look elsewhere (206).
set(rings_film ${rings_pond} ${rings_pose} --size 320x320 --set sun_strength=0 --set streaks=0 --set splashes=0 --set drips=0 --set rain=1)
foreach(way right break_206)
    set(settings "")
    if(way STREQUAL "break_206")
        set(settings --set break=206)
    endif()
    add_test(NAME rings_cpu_film_${way} COMMAND realtime_on_cpu ${rings_film} --set rings=2 ${settings} --set animate=1 --frames 24 --truth 64 --at-most 3)
    set_tests_properties(rings_cpu_film_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900)
endforeach()
set_tests_properties(rings_cpu_film_break_206 PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
# Over the finished picture (rings=1) they have smooth edges, which --truth has
# not: it asks one point per pixel. So the truth is a sum of 128 frames of that
# moment, each shifted a little. Error 3.4; 4.8 with rings=2, 8.8 without rings.
# Shifted the wrong way (207) or not at all (level) it must be far off.
add_test(NAME rings_cpu_smooth COMMAND realtime_on_cpu ${rings_film} --set rings=2 --set rt_sum=1 --set time=0.3833333 --frames 128 --out ${TEST_OUT}/rings_cpu_smooth.pfm)
set(rings_over_right --set rings=1)
set(rings_over_level --set rings=0)
set(rings_over_break_207 --set rings=1 --set break=207)
foreach(way right level break_207)
    add_test(NAME rings_cpu_over_${way} COMMAND realtime_on_cpu ${rings_film} ${rings_over_${way}} --set animate=1 --frames 24 --out ${TEST_OUT}/rings_cpu_over_${way}.pfm)
    add_test(NAME rings_cpu_over_${way}_judged COMMAND compare_light ${TEST_OUT}/rings_cpu_over_${way}.pfm ${TEST_OUT}/rings_cpu_smooth.pfm --at-most 4.2 --mean-within 0.005)
    set_tests_properties(rings_cpu_over_${way}_judged PROPERTIES FIXTURES_REQUIRED rings_cpu_over)
endforeach()
set_tests_properties(rings_cpu_smooth rings_cpu_over_right rings_cpu_over_level rings_cpu_over_break_207 PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP rings_cpu_over)
set_tests_properties(rings_cpu_over_level_judged rings_cpu_over_break_207_judged PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
# They leave nothing behind: after a film the last picture is, bit for bit, the
# one after a film of the same length in which the rings stood still.
add_test(NAME rings_cpu_moving COMMAND realtime_on_cpu ${rings_film} --set rings=1 --set animate=1 --frames 9 --out ${TEST_OUT}/rings_cpu_moving.pfm)
add_test(NAME rings_cpu_still COMMAND realtime_on_cpu ${rings_film} --set rings=1 --set time=0.133333333 --frames 9 --out ${TEST_OUT}/rings_cpu_still.pfm)
set_tests_properties(rings_cpu_moving rings_cpu_still PROPERTIES PROCESSORS 8 TIMEOUT 300 FIXTURES_SETUP rings_cpu_trail)
add_test(NAME rings_cpu_leave_no_trail COMMAND compare_light ${TEST_OUT}/rings_cpu_moving.pfm ${TEST_OUT}/rings_cpu_still.pfm --at-most 0.01)
set_tests_properties(rings_cpu_leave_no_trail PROPERTIES FIXTURES_REQUIRED rings_cpu_trail)
vkplay_run_test(rings_gpu_reference CODE 0 ARGS --model ${rings_pond} --camera ${rings_pose} --validate --set renderer=1 ${rings_view} --set samples=16
    --set bounces=4 --set rain=1 --screenshot ${TEST_OUT}/rings_gpu_reference.pfm)
vkplay_run_test(rings_gpu_realtime CODE 0 ARGS --model ${rings_pond} --camera ${rings_pose} --validate --set renderer=2 ${rings_view} --set rain=1
    --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --set samples=16 --screenshot ${TEST_OUT}/rings_gpu_realtime.pfm)
foreach(who reference realtime)
    set_tests_properties(rings_gpu_${who} PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP rings_gpu)
    add_test(NAME rings_gpu_${who}_is_right COMMAND compare_light ${TEST_OUT}/rings_gpu_${who}.pfm ${TEST_OUT}/rings_cpu_reference_rain.pfm --at-most 3.1 --mean-within 0.01)
    set_tests_properties(rings_gpu_${who}_is_right PROPERTIES FIXTURES_REQUIRED "rings_gpu;rings_cpu")
endforeach()

# Rings over the finished picture, as on the CPU, and with an upscaler.
set(rings_later ${rings_view} --set rain=1 --set streaks=0 --set splashes=0 --set drips=0 --frames 9)
add_test(NAME rings_cpu_after COMMAND realtime_on_cpu ${rings_pond} ${rings_pose} ${rings_later} --out ${TEST_OUT}/rings_cpu_after.pfm)
set_tests_properties(rings_cpu_after PROPERTIES PROCESSORS 8 TIMEOUT 300 FIXTURES_SETUP rings_after)
vkplay_run_test(rings_gpu_after CODE 0 ARGS --model ${rings_pond} --camera ${rings_pose} --validate --set renderer=2 ${rings_later} --screenshot ${TEST_OUT}/rings_gpu_after.pfm)
set_tests_properties(rings_gpu_after PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP rings_after)
add_test(NAME rings_gpu_after_as_on_cpu COMMAND compare_light ${TEST_OUT}/rings_gpu_after.pfm ${TEST_OUT}/rings_cpu_after.pfm --at-most 2 --mean-within 0.01)
set_tests_properties(rings_gpu_after_as_on_cpu PROPERTIES FIXTURES_REQUIRED rings_after)
foreach(upscaler 1 2 3)
    vkplay_run_test(rings_gpu_after_upscaler_${upscaler} CODE 0 ARGS --model ${rings_pond} --camera ${rings_pose} --validate --set renderer=2 ${rings_later}
        --set upscaler=${upscaler} --set scale=0.6 --screenshot ${TEST_OUT}/rings_gpu_after_upscaler_${upscaler}.pfm)
    set_tests_properties(rings_gpu_after_upscaler_${upscaler} PROPERTIES RUN_SERIAL ON TIMEOUT 180)
endforeach()

# While the rings spread, the reference cannot add anything up. It says so.
vkplay_run_test(rings_gpu_running CODE 0 REGEX "rings spread, so the reference starts again" ARGS --model ${rings_pond} --camera ${rings_pose} --validate
    --size 320x320 --set renderer=1 --set samples=4 --set rain=1 --set rings=1 --screenshot ${TEST_OUT}/rings_gpu_running.png)

# Drops on a pane close by, and strings of drops from the edge of a roof. The tests
# pane_drops_on_cpu, drips and rain_on_cpu ask for each of them. Here: is it the same
# picture on the GPU, and another one without them, or with a deliberate mistake
# (nothing washes small drops away, 303; drops do not get faster, 312)?
set(water_pane_drops ${REFERENCE_MODELS}/glass.gltf -0.5,0.65,0.62,8,-3 303)
set(water_drips ${rain_yard} ${rain_pose} 312)
set(water_view --size 320x320 --frames 4 --set time=3 --set rain=1 --set streaks=0 --set splashes=0 --set sun_size=0.53)
foreach(part pane_drops drips)
    list(GET water_${part} 0 model)
    list(GET water_${part} 1 pose)
    list(GET water_${part} 2 mistake)
    set(other_drips drips=0)
    set(other_pane_drops pane_drops=0)
    set(way_right ${part}=1)
    set(way_without ${other_${part}})
    set(way_wrong break=${mistake})
    foreach(way right without wrong)
        add_test(NAME water_cpu_${part}_${way} COMMAND realtime_on_cpu ${model} ${pose} ${water_view} --set ${way_${way}} --out ${TEST_OUT}/water_cpu_${part}_${way}.pfm)
        set_tests_properties(water_cpu_${part}_${way} PROPERTIES PROCESSORS 8 TIMEOUT 300 FIXTURES_SETUP water_cpu_${part})
    endforeach()
    # Strings of drops are faint: 0.31 without them, where drops on a pane make 4.7.
    foreach(way without wrong)
        add_test(NAME water_cpu_${part}_is_not_${way} COMMAND compare_light ${TEST_OUT}/water_cpu_${part}_${way}.pfm ${TEST_OUT}/water_cpu_${part}_right.pfm --at-most 0.2)
        set_tests_properties(water_cpu_${part}_is_not_${way} PROPERTIES FIXTURES_REQUIRED water_cpu_${part} PASS_REGULAR_EXPRESSION "light WRONG")
    endforeach()
    vkplay_run_test(water_gpu_${part} CODE 0 ARGS --model ${model} --camera ${pose} --validate --set renderer=2 ${water_view} --screenshot ${TEST_OUT}/water_gpu_${part}.pfm)
    set_tests_properties(water_gpu_${part} PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP water_gpu_${part})
    add_test(NAME water_gpu_${part}_as_on_cpu COMMAND compare_light ${TEST_OUT}/water_gpu_${part}.pfm ${TEST_OUT}/water_cpu_${part}_right.pfm --at-most 1.8 --mean-within 0.01)
    set_tests_properties(water_gpu_${part}_as_on_cpu PROPERTIES FIXTURES_REQUIRED "water_gpu_${part};water_cpu_${part}")
endforeach()
# With every upscaler, whose picture is larger than the G-buffer.
foreach(upscaler 1 2 3)
    vkplay_run_test(water_gpu_upscaler_${upscaler} CODE 0 ARGS --model ${REFERENCE_MODELS}/glass.gltf --camera -0.5,0.65,0.62,8,-3 --validate --set renderer=2
        --size 640x360 --frames 6 --set rain=1 --set upscaler=${upscaler} --set scale=0.6 --screenshot ${TEST_OUT}/water_gpu_upscaler_${upscaler}.pfm)
    set_tests_properties(water_gpu_upscaler_${upscaler} PROPERTIES RUN_SERIAL ON TIMEOUT 180)
endforeach()

# Switched on and off again it leaves no trace.
set(rain_scene --scene model --validate --size 641x359 --frames 8 --camera ${MODEL_POSE})
vkplay_run_test(rain_gpu_never CODE 0 ARGS ${rain_scene} --screenshot ${TEST_OUT}/rain_gpu_never.png)
vkplay_run_test(rain_gpu_was_on CODE 0 ARGS ${rain_scene} --set rain=1@2 --set rain=0@6 --screenshot ${TEST_OUT}/rain_gpu_was_on.png)
add_test(NAME rain_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/rain_gpu_was_on.png ${TEST_OUT}/rain_gpu_never.png)
set_tests_properties(rain_gpu_never rain_gpu_was_on PROPERTIES FIXTURES_SETUP rain_gpu_trace)
set_tests_properties(rain_gpu_leaves_no_trace PROPERTIES FIXTURES_REQUIRED rain_gpu_trace)

# After an upscaler, and through every resize.
vkplay_run_test(rain_gpu_selftest CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf --validate --selftest --set renderer=2 --set upscaler=1 --set scale=0.6 --set rain=1 --set rings=1 --set steam=1)
set_tests_properties(rain_gpu_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 180)
