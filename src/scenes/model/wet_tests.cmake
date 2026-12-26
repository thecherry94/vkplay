# Wet surfaces in the renderer. Included from CMakeLists.txt after
# rain_tests.cmake. wet_on_cpu tests the function by itself. Here: is it
# connected everywhere? Without rings and streaks, which have tests of their own.
#
# The reference by day; its faster version and the real-time paths must show
# the same. Dry, or with walls as wet as the ground (216), it is another picture.
set(wet_yard ${REFERENCE_MODELS}/lamps.gltf)
set(wet_pose 0.3,1.15,2.6,6,-12)
set(wet_view --size 256x256 --set rain=1 --set rings=0 --set time=0 --set sun_size=0.53)
set(wet_reference_right "")
set(wet_reference_fast --set fast=1 --set fast_cones=0)
set(wet_reference_dry --set wet=0)
set(wet_reference_break_216 --set break=216)
foreach(way right fast dry break_216)
    add_test(NAME wet_cpu_reference_${way} COMMAND path_on_cpu ${wet_yard} ${wet_pose} ${TEST_OUT}/wet_cpu_reference_${way}.pfm ${wet_view} --set samples=64 --set bounces=3 ${wet_reference_${way}})
    set_tests_properties(wet_cpu_reference_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP wet_cpu)
endforeach()
# Of the real-time paths the second surface counts as well, though it is wet on
# average only (0.3 % more light than closely looked at): if nothing but what the
# camera sees is wet (215), the mean light is off by 1 %.
set(wet_realtime_right "")
set(wet_realtime_break_215 --set break=215)
foreach(way right break_215)
    add_test(NAME wet_cpu_realtime_${way} COMMAND realtime_on_cpu ${wet_yard} ${wet_pose} ${wet_view} --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --exact 1 --frames 64 ${wet_realtime_${way}} --out ${TEST_OUT}/wet_cpu_realtime_${way}.pfm)
    set_tests_properties(wet_cpu_realtime_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP wet_cpu)
endforeach()
# Noise makes 8.5 of the difference between two samplings, so there the mean decides.
add_test(NAME wet_cpu_fast_is_right COMMAND compare_light ${TEST_OUT}/wet_cpu_reference_fast.pfm ${TEST_OUT}/wet_cpu_reference_right.pfm --at-most 0.5 --mean-within 0.001)
set_tests_properties(wet_cpu_fast_is_right PROPERTIES FIXTURES_REQUIRED wet_cpu)
add_test(NAME wet_cpu_realtime_is_right COMMAND compare_light ${TEST_OUT}/wet_cpu_realtime_right.pfm ${TEST_OUT}/wet_cpu_reference_right.pfm --at-most 9.5 --mean-within 0.005)
set_tests_properties(wet_cpu_realtime_is_right PROPERTIES FIXTURES_REQUIRED wet_cpu)
# The mistakes, each against its own way of tracing: there the noise is the same.
foreach(pair reference_dry:reference reference_break_216:reference realtime_break_215:realtime)
    string(REPLACE ":" ";" names ${pair})
    list(GET names 0 wrong)
    list(GET names 1 way)
    add_test(NAME wet_cpu_is_not_${wrong} COMMAND compare_light ${TEST_OUT}/wet_cpu_${wrong}.pfm ${TEST_OUT}/wet_cpu_${way}_right.pfm --at-most 3 --mean-within 0.006)
    set_tests_properties(wet_cpu_is_not_${wrong} PROPERTIES FIXTURES_REQUIRED wet_cpu PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()
# Rain that makes nothing wet is no rain, bit for bit.
add_test(NAME wet_cpu_no_rain COMMAND path_on_cpu ${wet_yard} ${wet_pose} ${TEST_OUT}/wet_cpu_no_rain.pfm ${wet_view} --set samples=64 --set bounces=3 --set rain=0)
set_tests_properties(wet_cpu_no_rain PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP wet_cpu)
add_test(NAME wet_cpu_dry_is_no_rain COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/wet_cpu_no_rain.pfm ${TEST_OUT}/wet_cpu_reference_dry.pfm)
set_tests_properties(wet_cpu_dry_is_no_rain PROPERTIES FIXTURES_REQUIRED wet_cpu)

# A floor and hair without a skin that mirrors get one from the water on them. If they do not (860), the lamp and the sky are missing in the floor.
set(wet_bare ${REFERENCE_MODELS}/bare.gltf)
set(wet_bare_pose 0,1.1,2.6,0,-14)
set(wet_bare_reference_right "")
set(wet_bare_reference_break_860 --set break=860)
set(wet_bare_realtime_right "")
set(wet_bare_realtime_break_860 --set break=860)
foreach(way right break_860)
    add_test(NAME wet_cpu_bare_reference_${way} COMMAND path_on_cpu ${wet_bare} ${wet_bare_pose} ${TEST_OUT}/wet_cpu_bare_reference_${way}.pfm ${wet_view} --set samples=64 --set bounces=3 ${wet_bare_reference_${way}})
    add_test(NAME wet_cpu_bare_realtime_${way} COMMAND realtime_on_cpu ${wet_bare} ${wet_bare_pose} ${wet_view} --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --exact 1 --frames 64 ${wet_bare_realtime_${way}} --out ${TEST_OUT}/wet_cpu_bare_realtime_${way}.pfm)
    set_tests_properties(wet_cpu_bare_reference_${way} wet_cpu_bare_realtime_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP wet_cpu_bare)
endforeach()
add_test(NAME wet_cpu_bare_realtime_is_right COMMAND compare_light ${TEST_OUT}/wet_cpu_bare_realtime_right.pfm ${TEST_OUT}/wet_cpu_bare_reference_right.pfm --at-most 9.5 --mean-within 0.006)
set_tests_properties(wet_cpu_bare_realtime_is_right PROPERTIES FIXTURES_REQUIRED wet_cpu_bare)
foreach(way reference realtime)
    add_test(NAME wet_cpu_bare_is_not_${way}_860 COMMAND compare_light ${TEST_OUT}/wet_cpu_bare_${way}_break_860.pfm ${TEST_OUT}/wet_cpu_bare_${way}_right.pfm --at-most 3 --mean-within 0.006)
    set_tests_properties(wet_cpu_bare_is_not_${way}_860 PROPERTIES FIXTURES_REQUIRED wet_cpu_bare PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()
vkplay_run_test(wet_gpu_bare CODE 0 ARGS --model ${wet_bare} --camera ${wet_bare_pose} --validate ${wet_view} --set renderer=2 --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --set samples=64 --screenshot ${TEST_OUT}/wet_gpu_bare.pfm)
set_tests_properties(wet_gpu_bare PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP wet_gpu_bare)
add_test(NAME wet_gpu_bare_is_right COMMAND compare_light ${TEST_OUT}/wet_gpu_bare.pfm ${TEST_OUT}/wet_cpu_bare_reference_right.pfm --at-most 9.5 --mean-within 0.01)
set_tests_properties(wet_gpu_bare_is_right PROPERTIES FIXTURES_REQUIRED "wet_cpu_bare;wet_gpu_bare")

# It does not rain into houses: the umbrella mender's bench behind the window
# hole, close by. If there were only roofs (230), it would be wet. The mean
# decides: the bench is no more than a part of the picture. (Between two computers
# that round differently 3.05 is noise alone, since a pane is in the window.)
set(wet_workshop ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf)
set(wet_workshop_pose 1.6,1.9,-6.3,-90,-28)
set(wet_workshop_view --size 160x120 --set rain=1 --set rings=0 --set time=0 --set sun_size=0.53 --set samples=64 --set bounces=2)
set(wet_indoors_right "")
set(wet_indoors_break_230 --set break=230)
foreach(way right break_230)
    add_test(NAME wet_cpu_indoors_${way} COMMAND path_on_cpu ${wet_workshop} ${wet_workshop_pose} ${TEST_OUT}/wet_cpu_indoors_${way}.pfm ${wet_workshop_view} ${wet_indoors_${way}})
    set_tests_properties(wet_cpu_indoors_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP wet_cpu_indoors)
endforeach()
add_test(NAME wet_cpu_indoors_is_not_break_230 COMMAND compare_light ${TEST_OUT}/wet_cpu_indoors_break_230.pfm ${TEST_OUT}/wet_cpu_indoors_right.pfm --at-most 4 --mean-within 0.006)
set_tests_properties(wet_cpu_indoors_is_not_break_230 PROPERTIES FIXTURES_REQUIRED wet_cpu_indoors PASS_REGULAR_EXPRESSION "light WRONG")
vkplay_run_test(wet_gpu_indoors CODE 0 ARGS --model ${wet_workshop} --camera ${wet_workshop_pose} --validate ${wet_workshop_view} --set renderer=1 --screenshot ${TEST_OUT}/wet_gpu_indoors.pfm)
set_tests_properties(wet_gpu_indoors PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP wet_gpu_indoors)
add_test(NAME wet_gpu_indoors_as_on_cpu COMMAND compare_light ${TEST_OUT}/wet_gpu_indoors.pfm ${TEST_OUT}/wet_cpu_indoors_right.pfm --at-most 4 --mean-within 0.006)
set_tests_properties(wet_gpu_indoors_as_on_cpu PROPERTIES FIXTURES_REQUIRED "wet_cpu_indoors;wet_gpu_indoors")

# Stones in wet asphalt are flat on top, a little askew. As round as drops
# (231) they send less light to a camera close to the ground. The noise makes 7.8
# of the difference between two samplings, so the mean decides: it is off by 3 %.
set(wet_stones_right "")
set(wet_stones_break_231 --set break=231)
foreach(way right break_231)
    add_test(NAME wet_cpu_stones_${way} COMMAND path_on_cpu ${wet_workshop} 0.05,0.45,3.35,8,-35 ${TEST_OUT}/wet_cpu_stones_${way}.pfm ${wet_workshop_view} ${wet_stones_${way}})
    set_tests_properties(wet_cpu_stones_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP wet_cpu_stones)
endforeach()
add_test(NAME wet_cpu_stones_is_not_break_231 COMMAND compare_light ${TEST_OUT}/wet_cpu_stones_break_231.pfm ${TEST_OUT}/wet_cpu_stones_right.pfm --at-most 9.5 --mean-within 0.006)
set_tests_properties(wet_cpu_stones_is_not_break_231 PROPERTIES FIXTURES_REQUIRED wet_cpu_stones PASS_REGULAR_EXPRESSION "light WRONG")

# The GPU: the reference, its faster version, the real-time paths, and the
# rasterizer's G-buffer below them. Then what has no counterpart on the CPU: it
# is wet after the rain as well, and leaves no trace when it is switched off.
set(wet_gpu ${REFERENCE_MODELS}/lamps.gltf --camera ${wet_pose} --validate ${wet_view})
vkplay_run_test(wet_gpu_reference CODE 0 ARGS --model ${wet_gpu} --set renderer=1 --set samples=64 --set bounces=3 --screenshot ${TEST_OUT}/wet_gpu_reference.pfm)
vkplay_run_test(wet_gpu_fast CODE 0 ARGS --model ${wet_gpu} --set renderer=1 --set samples=64 --set bounces=3 --set fast=1 --set fast_cones=0 --screenshot ${TEST_OUT}/wet_gpu_fast.pfm)
vkplay_run_test(wet_gpu_realtime CODE 0 ARGS --model ${wet_gpu} --set renderer=2 --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --set samples=64 --screenshot ${TEST_OUT}/wet_gpu_realtime.pfm)
vkplay_run_test(wet_gpu_break_215 CODE 0 ARGS --model ${wet_gpu} --set renderer=2 --set streaks=0 --set splashes=0 --set drips=0 --set rt_sum=1 --set samples=64 --set break=215 --screenshot ${TEST_OUT}/wet_gpu_break_215.pfm)
foreach(way reference fast realtime break_215)
    set_tests_properties(wet_gpu_${way} PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP wet_gpu)
endforeach()
foreach(way reference fast)
    add_test(NAME wet_gpu_${way}_is_right COMMAND compare_light ${TEST_OUT}/wet_gpu_${way}.pfm ${TEST_OUT}/wet_cpu_reference_right.pfm --at-most 9.5 --mean-within 0.005)
endforeach()
add_test(NAME wet_gpu_realtime_is_right COMMAND compare_light ${TEST_OUT}/wet_gpu_realtime.pfm ${TEST_OUT}/wet_cpu_reference_right.pfm --at-most 9.5 --mean-within 0.01)
add_test(NAME wet_gpu_is_not_break_215 COMMAND compare_light ${TEST_OUT}/wet_gpu_break_215.pfm ${TEST_OUT}/wet_gpu_realtime.pfm --at-most 3 --mean-within 0.006)
set_tests_properties(wet_gpu_is_not_break_215 PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
set_tests_properties(wet_gpu_reference_is_right wet_gpu_fast_is_right wet_gpu_realtime_is_right wet_gpu_is_not_break_215 PROPERTIES FIXTURES_REQUIRED "wet_cpu;wet_gpu")
set(wet_scene --scene model --validate --size 641x359 --frames 8 --camera ${MODEL_POSE})
vkplay_run_test(wet_gpu_never CODE 0 ARGS ${wet_scene} --screenshot ${TEST_OUT}/wet_gpu_never.png)
vkplay_run_test(wet_gpu_was CODE 0 ARGS ${wet_scene} --set wet=1@2 --set wet=0@6 --screenshot ${TEST_OUT}/wet_gpu_was.png)
vkplay_run_test(wet_gpu_after_rain CODE 0 ARGS ${wet_scene} --set wet=1 --screenshot ${TEST_OUT}/wet_gpu_after_rain.png)
set_tests_properties(wet_gpu_never wet_gpu_was wet_gpu_after_rain PROPERTIES RUN_SERIAL ON FIXTURES_SETUP wet_gpu_trace)
add_test(NAME wet_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/wet_gpu_was.png ${TEST_OUT}/wet_gpu_never.png)
add_test(NAME wet_gpu_after_rain_is_wet COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/wet_gpu_after_rain.png ${TEST_OUT}/wet_gpu_never.png)
set_tests_properties(wet_gpu_after_rain_is_wet PROPERTIES WILL_FAIL ON)
set_tests_properties(wet_gpu_leaves_no_trace wet_gpu_after_rain_is_wet PROPERTIES FIXTURES_REQUIRED wet_gpu_trace)
