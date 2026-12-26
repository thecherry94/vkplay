# Used things in the renderer (base/ages.h, aged.slang). Included from CMakeLists.txt after wet_tests.cmake. ages_on_cpu tests the
# arithmetic by itself. Here: do all renderers show the same dirt, by day and by lamplight, and is a scene that asks for none left alone?
#
# worn.gltf has a wall whose foot goes down over a kerb, a sill above it, an iron door, crates and a mirror. The reference looks closely at
# every surface; its fast version must do the same.
set(ages_yard ${REFERENCE_MODELS}/worn.gltf)
set(ages_pose 0.45,1.05,1.9,14,-10)
set(ages_view --size 256x256 --set sun_size=0.53 --set sun_azimuth=20 --set sun_elevation=50)
set(ages_reference_right "")
set(ages_reference_fast --set fast=1 --set fast_cones=0)
set(ages_reference_new --set age=0)
set(ages_reference_break_720 --set break=720)
set(ages_reference_break_726 --set break=726)
foreach(way right fast new break_720 break_726)
    add_test(NAME ages_cpu_reference_${way} COMMAND path_on_cpu ${ages_yard} ${ages_pose} ${TEST_OUT}/ages_cpu_reference_${way}.pfm ${ages_view} --set samples=64 --set bounces=3 ${ages_reference_${way}})
    set_tests_properties(ages_cpu_reference_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP ages_cpu)
endforeach()
# What real-time paths meet after a bounce is used on average only. If all of it were new (728), there would be too much light.
set(ages_realtime_right "")
set(ages_realtime_break_728 --set break=728)
foreach(way right break_728)
    add_test(NAME ages_cpu_realtime_${way} COMMAND realtime_on_cpu ${ages_yard} ${ages_pose} ${ages_view} --set rt_sum=1 --exact 1 --frames 64 ${ages_realtime_${way}} --out ${TEST_OUT}/ages_cpu_realtime_${way}.pfm)
    set_tests_properties(ages_cpu_realtime_${way} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP ages_cpu)
endforeach()
add_test(NAME ages_cpu_fast_is_right COMMAND compare_light ${TEST_OUT}/ages_cpu_reference_fast.pfm ${TEST_OUT}/ages_cpu_reference_right.pfm --at-most 0.5 --mean-within 0.001)
add_test(NAME ages_cpu_realtime_is_right COMMAND compare_light ${TEST_OUT}/ages_cpu_realtime_right.pfm ${TEST_OUT}/ages_cpu_reference_right.pfm --at-most 9.5 --mean-within 0.006)
set_tests_properties(ages_cpu_fast_is_right ages_cpu_realtime_is_right PROPERTIES FIXTURES_REQUIRED ages_cpu)
# New things (age=0), the ground at the lower end of a thing instead of where it is (720), chalk on enamel (726), and new things after a bounce (728):
# each is another picture. Both runs have the same random numbers, so without the mistake nothing at all would differ. The first three must miss the very
# limits that the fast version has to keep; of the last the light tells.
foreach(case "new:reference:0.5:0.001" "break_720:reference:0.5:0.001" "break_726:reference:0.5:0.001" "break_728:realtime:3:0.002")
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 wrong)
    list(GET case 1 way)
    list(GET case 2 most)
    list(GET case 3 within)
    add_test(NAME ages_cpu_is_not_${wrong} COMMAND compare_light ${TEST_OUT}/ages_cpu_${way}_${wrong}.pfm ${TEST_OUT}/ages_cpu_${way}_right.pfm --at-most ${most} --mean-within ${within})
    set_tests_properties(ages_cpu_is_not_${wrong} PROPERTIES FIXTURES_REQUIRED ages_cpu PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()

# The card: the reference, its fast version and the real-time paths. In the last, what the eye sees comes from the G-buffer, once drawn and once
# found by rays.
set(ages_gpu ${ages_yard} --camera ${ages_pose} --validate ${ages_view} --set samples=64)
vkplay_run_test(ages_gpu_reference CODE 0 ARGS --model ${ages_gpu} --set renderer=1 --set bounces=3 --screenshot ${TEST_OUT}/ages_gpu_reference.pfm)
vkplay_run_test(ages_gpu_fast CODE 0 ARGS --model ${ages_gpu} --set renderer=1 --set bounces=3 --set fast=1 --set fast_cones=0 --screenshot ${TEST_OUT}/ages_gpu_fast.pfm)
vkplay_run_test(ages_gpu_realtime CODE 0 ARGS --model ${ages_gpu} --set renderer=2 --set rt_sum=1 --screenshot ${TEST_OUT}/ages_gpu_realtime.pfm)
vkplay_run_test(ages_gpu_view_rays CODE 0 ARGS --model ${ages_gpu} --set renderer=2 --set rt_sum=1 --set view_rays=1 --screenshot ${TEST_OUT}/ages_gpu_view_rays.pfm)
foreach(way reference fast realtime view_rays)
    set_tests_properties(ages_gpu_${way} PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP ages_gpu)
    add_test(NAME ages_gpu_${way}_is_right COMMAND compare_light ${TEST_OUT}/ages_gpu_${way}.pfm ${TEST_OUT}/ages_cpu_reference_right.pfm --at-most 9.5 --mean-within 0.01)
    set_tests_properties(ages_gpu_${way}_is_right PROPERTIES FIXTURES_REQUIRED "ages_cpu;ages_gpu")
endforeach()
view_rays(used 2 reference/worn ${ages_pose})
# Switched off it leaves no trace.
foreach(way never was)
    set(settings --set age=0)
    if(way STREQUAL was)
        set(settings --set age=1@2 --set age=0@6)
    endif()
    vkplay_run_test(ages_gpu_${way} CODE 0 ARGS --model ${ages_yard} --camera ${ages_pose} --validate --size 641x359 --frames 8 ${settings} --screenshot ${TEST_OUT}/ages_gpu_${way}.png)
    set_tests_properties(ages_gpu_${way} PROPERTIES RUN_SERIAL ON FIXTURES_SETUP ages_gpu_trace)
endforeach()
vkplay_run_test(ages_gpu_now CODE 0 REGEX "used things: 4 stand on the ground, 2 marks" ARGS --model ${ages_yard} --camera ${ages_pose} --validate --size 641x359 --frames 8 --screenshot ${TEST_OUT}/ages_gpu_now.png)
set_tests_properties(ages_gpu_now PROPERTIES RUN_SERIAL ON FIXTURES_SETUP ages_gpu_trace)
add_test(NAME ages_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/ages_gpu_was.png ${TEST_OUT}/ages_gpu_never.png)
add_test(NAME ages_gpu_shows COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/ages_gpu_now.png ${TEST_OUT}/ages_gpu_never.png)
set_tests_properties(ages_gpu_shows PROPERTIES WILL_FAIL ON)
set_tests_properties(ages_gpu_leaves_no_trace ages_gpu_shows PROPERTIES FIXTURES_REQUIRED ages_gpu_trace)
