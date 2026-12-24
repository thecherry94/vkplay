# The sky at a time of day in the renderers. Included from CMakeLists.txt after
# the night. air and day_sky_on_cpu test the air, the picture of the sky and
# its tables without a GPU. Here: all renderers show the same day, both ways of
# following paths find the same light, and a clock that runs arrives everywhere.
reference_scene(day corner)
set(day_model --model ${REFERENCE_MODELS}/${day_file}.gltf)
set(day_evening --set time_of_day=17.2 --set north=90)

# Nothing but sky, without and with the sun's disc in the picture.
foreach(renderer 0 1 2)
    vkplay_run_test(day_gpu_sky_${renderer} CODE 0 ARGS ${day_model} --camera 0,50,0,40,10 --validate --size 640x360 ${day_evening}
        --set renderer=${renderer} --set rt_sum=1 --set samples=16 --screenshot ${TEST_OUT}/day_gpu_sky_${renderer}.pfm)
    set_tests_properties(day_gpu_sky_${renderer} PROPERTIES FIXTURES_SETUP day_gpu_sky)
endforeach()
foreach(renderer 1 2)
    add_test(NAME day_gpu_sky_is_the_same_${renderer} COMMAND compare_light ${TEST_OUT}/day_gpu_sky_${renderer}.pfm ${TEST_OUT}/day_gpu_sky_0.pfm
        --exposure -9 --at-most 2 --mean-within 0.005)
    set_tests_properties(day_gpu_sky_is_the_same_${renderer} PROPERTIES FIXTURES_REQUIRED day_gpu_sky)
endforeach()

# The sum of many paths, by the reference and in real time. With mistake 401 the
# tables tell how likely a direction is, and it is not true.
set(day_way_reference --set renderer=1 --set bounces=16 --set samples=1024)
set(day_way_realtime --set renderer=2 --set rt_sum=1 --set rt_bounces=16 --set samples=1024)
set(day_way_break_401 ${day_way_realtime} --set break=401)
foreach(way reference realtime break_401)
    vkplay_run_test(day_gpu_light_${way} CODE 0 ARGS ${day_model} --camera ${day_pose} --validate --size ${REFERENCE_SIZE} ${day_evening}
        ${day_way_${way}} --screenshot ${TEST_OUT}/day_gpu_light_${way}.pfm)
    set_tests_properties(day_gpu_light_${way} PROPERTIES RUN_SERIAL ON TIMEOUT 400 FIXTURES_SETUP day_gpu_light)
endforeach()
foreach(way realtime break_401)
    add_test(NAME day_gpu_light_${way}_content COMMAND compare_light ${TEST_OUT}/day_gpu_light_${way}.pfm ${TEST_OUT}/day_gpu_light_reference.pfm
        --exposure -9 --at-most 2 --mean-within 0.01)
    set_tests_properties(day_gpu_light_${way}_content PROPERTIES FIXTURES_REQUIRED day_gpu_light)
endforeach()
set_tests_properties(day_gpu_light_break_401_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# The hour is changed in the middle of the run, by hand, out of the older sky and by a clock that stops
# (`time` holds it). The last picture is that of a run in which it was so from the
# start. Under the moon, whose light stays, only the sky changes: then sums must begin again for its sake (404).
set(day_change ${day_model} --camera ${day_pose} --validate --size 320x180 --frames 12)
foreach(renderer 0 1)
    set(paths --set renderer=${renderer} --set samples=8 --set samples_per_frame=4)
    set(day_ends_steady --set time_of_day=17.2)
    set(day_ends_by_hand --set time_of_day=9 --set time_of_day=17.2@4)
    set(day_ends_out_of_night --set night=1 --set time_of_day=17.2@4)
    set(day_ends_by_clock --set time_of_day=17 --set day_speed=360 --set time=2@4)
    set(day_ends_moon_steady --set moon=1 --set time_of_day=18.95)
    set(day_ends_moon --set moon=1 --set time_of_day=21 --set time_of_day=18.95@4)
    set(day_ends_moon_unseen ${day_ends_moon} --set break=404)
    foreach(way steady by_hand out_of_night by_clock moon_steady moon moon_unseen)
        vkplay_run_test(day_gpu_${way}_${renderer} CODE 0 ARGS ${day_change} ${paths} ${day_ends_${way}} --screenshot ${TEST_OUT}/day_gpu_${way}_${renderer}.png)
        set_tests_properties(day_gpu_${way}_${renderer} PROPERTIES FIXTURES_SETUP day_gpu_change_${renderer})
    endforeach()
    foreach(way by_hand out_of_night by_clock)
        add_test(NAME day_gpu_${way}_${renderer}_content COMMAND ${CMAKE_COMMAND} -E compare_files
            ${TEST_OUT}/day_gpu_${way}_${renderer}.png ${TEST_OUT}/day_gpu_steady_${renderer}.png)
        set_tests_properties(day_gpu_${way}_${renderer}_content PROPERTIES FIXTURES_REQUIRED day_gpu_change_${renderer})
    endforeach()
endforeach()
foreach(way moon moon_unseen)
    add_test(NAME day_gpu_${way}_1_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/day_gpu_${way}_1.png ${TEST_OUT}/day_gpu_moon_steady_1.png)
    set_tests_properties(day_gpu_${way}_1_content PROPERTIES FIXTURES_REQUIRED day_gpu_change_1)
endforeach()
set_tests_properties(day_gpu_moon_unseen_1_content PROPERTIES WILL_FAIL ON)

# A photograph is the surroundings, at any hour.
vkplay_run_test(day_gpu_photograph CODE 0 REGEX "time_of_day is ignored" ARGS ${day_model} --camera ${day_pose} --validate --size 320x180
    --environment ${REFERENCE_MODELS}/white.hdr --set time_of_day=12 --set renderer=1 --set samples=1 --screenshot ${TEST_OUT}/day_gpu_photograph.png)
