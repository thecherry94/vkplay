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
# start.
set(day_change ${day_model} --camera ${day_pose} --validate --size 320x180 --frames 12)
foreach(renderer 0 1)
    set(paths --set renderer=${renderer} --set samples=8 --set samples_per_frame=4)
    set(day_ends_steady --set time_of_day=17.2)
    set(day_ends_by_hand --set time_of_day=9 --set time_of_day=17.2@4)
    set(day_ends_out_of_night --set night=1 --set time_of_day=17.2@4)
    set(day_ends_by_clock --set time_of_day=17 --set day_speed=360 --set time=2@4)
    foreach(way steady by_hand out_of_night by_clock)
        vkplay_run_test(day_gpu_${way}_${renderer} CODE 0 ARGS ${day_change} ${paths} ${day_ends_${way}} --screenshot ${TEST_OUT}/day_gpu_${way}_${renderer}.png)
        set_tests_properties(day_gpu_${way}_${renderer} PROPERTIES FIXTURES_SETUP day_gpu_change_${renderer})
    endforeach()
    foreach(way by_hand out_of_night by_clock)
        add_test(NAME day_gpu_${way}_${renderer}_content COMMAND ${CMAKE_COMMAND} -E compare_files
            ${TEST_OUT}/day_gpu_${way}_${renderer}.png ${TEST_OUT}/day_gpu_steady_${renderer}.png)
        set_tests_properties(day_gpu_${way}_${renderer}_content PROPERTIES FIXTURES_REQUIRED day_gpu_change_${renderer})
    endforeach()
endforeach()

# A clock that stands lets the reference add up, also under clouds: all 24 samples are in the picture. For a day every such picture had only those of its last frame, since the
# clouds are read from another place in every frame.
vkplay_run_test(day_gpu_adds_up_under_clouds CODE 0 REGEX "path tracer: 24 samples per pixel" ARGS ${day_model} --camera ${day_pose} --size 160x90 ${day_evening} --set clouds=0.4
    --set cloud_shadows=1 --set time=3 --set renderer=1 --set samples=24 --set samples_per_frame=2 --screenshot ${TEST_OUT}/day_gpu_adds_up_under_clouds.png)

# And when there is no hour any more, nothing of it stays: neither its light nor the shadows of its clouds, which hold the light of the
# sun they were made for.
foreach(way never over)
    set(hours --set cloud_shadows=1 --set clouds=0.6)
    if(way STREQUAL "over")
        list(APPEND hours --set time_of_day=9 --set time_of_day=-1@8)
    endif()
    vkplay_run_test(day_gpu_is_${way} CODE 0 ARGS ${day_change} ${hours} --screenshot ${TEST_OUT}/day_gpu_is_${way}.png)
    set_tests_properties(day_gpu_is_${way} PROPERTIES FIXTURES_SETUP day_gpu_over)
endforeach()
add_test(NAME day_gpu_is_over_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/day_gpu_is_over.png ${TEST_OUT}/day_gpu_is_never.png)
set_tests_properties(day_gpu_is_over_content PROPERTIES FIXTURES_REQUIRED day_gpu_over)

# A clock stops, and the light with it. But the sky is still being painted, slice by slice, for eight more frames. A sum
# that begins with the last change of the light would keep samples of a sky that is half old (404).
set(day_stops ${day_model} --camera ${day_pose} --validate --size 320x180 --frames 40 --set renderer=1 --set samples=8 --set samples_per_frame=4 --set time_of_day=18 --set day_speed=60)
set(day_stops_steady --set time=0.1)
set(day_stops_seen --set time=0.1@6)
set(day_stops_unseen --set time=0.1@6 --set break=404)
foreach(way steady seen unseen)
    vkplay_run_test(day_gpu_stops_${way} CODE 0 ARGS ${day_stops} ${day_stops_${way}} --screenshot ${TEST_OUT}/day_gpu_stops_${way}.pfm)
    set_tests_properties(day_gpu_stops_${way} PROPERTIES FIXTURES_SETUP day_gpu_stops)
endforeach()
foreach(way seen unseen)
    add_test(NAME day_gpu_stops_${way}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/day_gpu_stops_${way}.pfm ${TEST_OUT}/day_gpu_stops_steady.pfm)
    set_tests_properties(day_gpu_stops_${way}_content PROPERTIES FIXTURES_REQUIRED day_gpu_stops)
endforeach()
set_tests_properties(day_gpu_stops_unseen_content PROPERTIES WILL_FAIL ON)

# A day that is made faster or slower on the way goes on from the hour it has reached, and from where the wind has carried the clouds.
# That happens in the last frame, so the picture is nearly that of a run in which nothing changes: the sun is 10 seconds of a day apart, and
# the clouds 30 m, which their sharp edges show (7). As it was, the hour was the speed times all the time that had passed. It jumped by 17 minutes, the clouds by three kilometres (error 20 to 27).
# And if somebody sets the hour that it is, nothing changes at all; the clouds began again from where they had been at first. That needs a few frames to be seen.
set(day_turns ${day_model} --validate --size 320x180 --frames 102 --set time_of_day=15)
set(day_turn_slow)
set(day_turn_faster --set day_speed=600@101)
set(day_turn_racing --set day_speed=600)
set(day_turn_stops --set day_speed=600 --set day_speed=0@101)
set(day_turn_set --set day_speed=600 --set time_of_day=15.247222@90)
set(day_sees_ground --camera ${day_pose})
set(day_sees_clouds --camera 0,50,0,40,25 --set clouds=0.5 --set cloud_wind=30 --set north=90)
foreach(sees ground clouds)
    foreach(way slow faster racing stops set)
        vkplay_run_test(day_gpu_turn_${sees}_${way} CODE 0 ARGS ${day_turns} ${day_sees_${sees}} ${day_turn_${way}} --screenshot ${TEST_OUT}/day_gpu_turn_${sees}_${way}.pfm)
        set_tests_properties(day_gpu_turn_${sees}_${way} PROPERTIES TIMEOUT 120 FIXTURES_SETUP day_gpu_turn_${sees})
    endforeach()
    foreach(pair faster:slow stops:racing set:racing)
        string(REPLACE ":" ";" pair ${pair})
        list(GET pair 0 way)
        list(GET pair 1 right)
        add_test(NAME day_gpu_turn_${sees}_${way}_content COMMAND compare_light ${TEST_OUT}/day_gpu_turn_${sees}_${way}.pfm ${TEST_OUT}/day_gpu_turn_${sees}_${right}.pfm
            --exposure -9 --at-most 9 --mean-within 0.02)
        set_tests_properties(day_gpu_turn_${sees}_${way}_content PROPERTIES FIXTURES_REQUIRED day_gpu_turn_${sees})
    endforeach()
endforeach()

# No memory in frames 3 to 5, when there first is a day, or first are clouds. Nothing half-made is used: once there is
# memory again both come, and the last picture is that of a run that had enough. Without a sky a frame stays black; without clouds it only has none.
set(day_first ${day_model} --camera ${day_pose} --validate --size 320x180 --frames 20 --set time=5)
set(day_first_sky --set time_of_day=12@3)
set(day_first_clouds --set time_of_day=12 --set clouds=0.5@3)
foreach(what sky clouds)
    vkplay_run_test(day_gpu_first_${what} CODE 0 ARGS ${day_first} ${day_first_${what}} --screenshot ${TEST_OUT}/day_gpu_first_${what}.pfm)
    set(code 0)
    if(what STREQUAL "sky")
        set(code 1)
    endif()
    vkplay_run_test(day_gpu_first_${what}_no_memory CODE ${code} REGEX "wrote" ARGS ${day_first} ${day_first_${what}} --inject-error memory
        --screenshot ${TEST_OUT}/day_gpu_first_${what}_no_memory.pfm)
    add_test(NAME day_gpu_first_${what}_comes COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/day_gpu_first_${what}_no_memory.pfm ${TEST_OUT}/day_gpu_first_${what}.pfm)
    set_tests_properties(day_gpu_first_${what} day_gpu_first_${what}_no_memory PROPERTIES FIXTURES_SETUP day_gpu_first_${what})
    set_tests_properties(day_gpu_first_${what}_comes PROPERTIES FIXTURES_REQUIRED day_gpu_first_${what})
endforeach()

# A photograph is the surroundings, at any hour.
vkplay_run_test(day_gpu_photograph CODE 0 REGEX "time_of_day is ignored" ARGS ${day_model} --camera ${day_pose} --validate --size 320x180
    --environment ${REFERENCE_MODELS}/white.hdr --set time_of_day=12 --set renderer=1 --set samples=1 --screenshot ${TEST_OUT}/day_gpu_photograph.png)

# Fog and steam remember their light over many frames. While a clock runs it changes in every one of them.
# The last picture, against one of the same moment for which the clock was held from the start: 500 times the real
# speed, just after sunset. Not if each colour of the sun is judged by itself (405): then the memory is empty while
# the sun sets, and afterwards it does not see that the sky gets darker. Without paths, whose noise would hide it.
set(day_air --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf --camera -0.3,1.15,0.4,0,-4 --size 640x360 --frames 60 --validate
    --set north=100 --set fog=0.04 --set fog_height=6 --set steam=1)
set(day_air_held --set time_of_day=18.2)
set(day_air_running --set time_of_day=18.063426 --set day_speed=500)
set(day_air_break_405 ${day_air_running} --set break=405)
foreach(way held running break_405)
    vkplay_run_test(day_gpu_air_${way} CODE 0 ARGS ${day_air} ${day_air_${way}} --screenshot ${TEST_OUT}/day_gpu_air_${way}.pfm)
    set_tests_properties(day_gpu_air_${way} PROPERTIES FIXTURES_SETUP day_gpu_air)
endforeach()
foreach(way running break_405)
    add_test(NAME day_gpu_air_${way}_content COMMAND compare_light ${TEST_OUT}/day_gpu_air_${way}.pfm ${TEST_OUT}/day_gpu_air_held.pfm
        --exposure -2 --at-most 3 --mean-within 0.05)
    set_tests_properties(day_gpu_air_${way}_content PROPERTIES FIXTURES_REQUIRED day_gpu_air)
endforeach()
set_tests_properties(day_gpu_air_break_405_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# Clouds that have drifted for five seconds at 30 m/s, through more than two maps, against a run that begins at that
# moment and holds it. In the reference too, whose branch of the frame has to make the maps itself. Looking at the sky
# only, so that no noise is in the picture. 408: the wind is forgotten when a map is read. Edges of clouds are sharp, and
# where the wind has carried them they are off by a texel: that makes 4.9, the mistake 19.
set(day_clouds ${day_model} --camera 0,50,0,40,25 --validate --size 640x360 --set clouds=0.5 --set cloud_wind=30 --set time_of_day=15 --set north=90)
foreach(renderer 0 1)
    set(day_clouds_held --frames 3 --set time=5)
    set(day_clouds_drifted --frames 301)
    set(day_clouds_break_408 --frames 301 --set break=408)
    foreach(way held drifted break_408)
        vkplay_run_test(day_gpu_clouds_${way}_${renderer} CODE 0 ARGS ${day_clouds} ${day_clouds_${way}} --set renderer=${renderer} --set samples=4 --set samples_per_frame=4
            --screenshot ${TEST_OUT}/day_gpu_clouds_${way}_${renderer}.pfm)
        set_tests_properties(day_gpu_clouds_${way}_${renderer} PROPERTIES FIXTURES_SETUP day_gpu_clouds_${renderer})
    endforeach()
    foreach(way drifted break_408)
        add_test(NAME day_gpu_clouds_${way}_${renderer}_content COMMAND compare_light ${TEST_OUT}/day_gpu_clouds_${way}_${renderer}.pfm ${TEST_OUT}/day_gpu_clouds_held_${renderer}.pfm
            --exposure -10 --at-most 8 --mean-within 0.02)
        set_tests_properties(day_gpu_clouds_${way}_${renderer}_content PROPERTIES FIXTURES_REQUIRED day_gpu_clouds_${renderer})
    endforeach()
    set_tests_properties(day_gpu_clouds_break_408_${renderer}_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()

# Whoever stands 900 m to windward sees the clouds that come over in nine seconds of the strongest wind. Not if the sky is that over the middle of the world, wherever one goes (761).
set(day_walked ${day_model} --validate --size 640x360 --frames 3 --set renderer=0 --set clouds=0.5 --set cloud_wind=100 --set time_of_day=15 --set north=180)
vkplay_run_test(day_gpu_walked_wind CODE 0 ARGS ${day_walked} --camera 0,50,0,40,40 --set time=9 --screenshot ${TEST_OUT}/day_gpu_walked_wind.pfm)
vkplay_run_test(day_gpu_walked_there CODE 0 ARGS ${day_walked} --camera -900,50,0,40,40 --set time=0 --screenshot ${TEST_OUT}/day_gpu_walked_there.pfm)
vkplay_run_test(day_gpu_walked_break_761 CODE 0 ARGS ${day_walked} --camera -900,50,0,40,40 --set time=0 --set break=761 --screenshot ${TEST_OUT}/day_gpu_walked_break_761.pfm)
foreach(way there break_761)
    add_test(NAME day_gpu_walked_${way}_content COMMAND compare_light ${TEST_OUT}/day_gpu_walked_${way}.pfm ${TEST_OUT}/day_gpu_walked_wind.pfm --exposure -10 --at-most 8 --mean-within 0.02)
    set_tests_properties(day_gpu_walked_${way}_content PROPERTIES FIXTURES_REQUIRED day_gpu_walked)
endforeach()
set_tests_properties(day_gpu_walked_wind day_gpu_walked_there day_gpu_walked_break_761 PROPERTIES FIXTURES_SETUP day_gpu_walked)
set_tests_properties(day_gpu_walked_break_761_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# Two frames after somebody has asked for many clouds the sky is still the old one, and so are the shadows on the land. Not if those come first (763).
set(day_asked ${day_model} --validate --size 320x180 --camera ${day_pose} --set renderer=0 --set cloud_shadows=1 --set clouds=0.1 --set time_of_day=12)
vkplay_run_test(day_gpu_asked_before CODE 0 ARGS ${day_asked} --frames 23 --screenshot ${TEST_OUT}/day_gpu_asked_before.pfm)
vkplay_run_test(day_gpu_asked_after CODE 0 ARGS ${day_asked} --frames 23 --set clouds=1@20 --screenshot ${TEST_OUT}/day_gpu_asked_after.pfm)
vkplay_run_test(day_gpu_asked_break_763 CODE 0 ARGS ${day_asked} --frames 23 --set clouds=1@20 --set break=763 --screenshot ${TEST_OUT}/day_gpu_asked_break_763.pfm)
foreach(way after break_763)
    add_test(NAME day_gpu_asked_${way}_content COMMAND compare_light ${TEST_OUT}/day_gpu_asked_${way}.pfm ${TEST_OUT}/day_gpu_asked_before.pfm --exposure -10 --at-most 2 --mean-within 0.05)
    set_tests_properties(day_gpu_asked_${way}_content PROPERTIES FIXTURES_REQUIRED day_gpu_asked)
endforeach()
set_tests_properties(day_gpu_asked_before day_gpu_asked_after day_gpu_asked_break_763 PROPERTIES FIXTURES_SETUP day_gpu_asked)
set_tests_properties(day_gpu_asked_break_763_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# Eyes read the map of the clouds pixel by pixel, not the picture of the sky, which is three times as coarse (762). In each renderer: the two are not the same (1.7), but equally bright.
foreach(renderer 0 1 2)
    foreach(way seen painted)
        set(day_eyes_painted --set break=762)
        vkplay_run_test(day_gpu_eyes_${way}_${renderer} CODE 0 ARGS ${day_model} --camera 0,50,0,40,25 --validate --size 1920x1080 --frames 3 --set time=5 --set clouds=0.5 --set time_of_day=15 --set north=90
            --set renderer=${renderer} --set samples=1 ${day_eyes_${way}} --screenshot ${TEST_OUT}/day_gpu_eyes_${way}_${renderer}.pfm)
        set_tests_properties(day_gpu_eyes_${way}_${renderer} PROPERTIES FIXTURES_SETUP day_gpu_eyes_${renderer})
    endforeach()
    add_test(NAME day_gpu_eyes_${renderer}_content COMMAND compare_light ${TEST_OUT}/day_gpu_eyes_painted_${renderer}.pfm ${TEST_OUT}/day_gpu_eyes_seen_${renderer}.pfm --exposure -10 --at-most 0.5 --mean-within 0.02)
    set_tests_properties(day_gpu_eyes_${renderer}_content PROPERTIES FIXTURES_REQUIRED day_gpu_eyes_${renderer} PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()

# A closed cover takes the sun away. If the sun shines through clouds (409) the scene is another one.
foreach(way covered break_409)
    set(day_sun_break_409 --set break=409)
    vkplay_run_test(day_gpu_sun_${way} CODE 0 ARGS ${day_model} --camera ${day_pose} --validate --size 320x180 --frames 4 --set time_of_day=12 --set clouds=1 ${day_sun_${way}}
        --screenshot ${TEST_OUT}/day_gpu_sun_${way}.pfm)
    set_tests_properties(day_gpu_sun_${way} PROPERTIES FIXTURES_SETUP day_gpu_sun)
endforeach()
add_test(NAME day_gpu_sun_break_409_content COMMAND compare_light ${TEST_OUT}/day_gpu_sun_break_409.pfm ${TEST_OUT}/day_gpu_sun_covered.pfm --exposure -8 --at-most 4 --mean-within 0.05)
set_tests_properties(day_gpu_sun_break_409_content PROPERTIES FIXTURES_REQUIRED day_gpu_sun PASS_REGULAR_EXPRESSION "light WRONG")
