# The night sky in the renderers. Included from CMakeLists.txt after the
# real-time paths. night_sky and environment test the picture of the sky and
# its tables without a GPU. Here: every renderer shows the same night, and a
# change of the sky in the middle of a run arrives everywhere.
set(night_sky_on --set night=1 --set clouds=0.5 --set stars=1 --set moon=1)

# The sum of many paths, on the CPU and on the GPU, by both path tracers.
# `metals` mirrors the sky; it goes without a moon, whose light, thrown onto
# the floor by rough metal, is found by chance and would drown differences in
# noise. The moon shines on `corner`. The sun left shining (118) is a
# different picture. --exposure: judged as bright as somebody would look at it.
set(night_light_metals --set night=1 --set clouds=0.5 --set stars=1)
set(night_light_corner ${night_sky_on} --set sun_size=0.53)
set(night_realtime --set renderer=2 --set rt_sum=1 --set rt_bounces=16 --set samples=512)
set(night_paths --set renderer=1 --set bounces=16 --set samples=512)
set(night_break_118 ${night_realtime} --set break=118)
foreach(scene metals corner)
    reference_scene(night ${scene})
    set(light --size ${REFERENCE_SIZE} ${night_light_${scene}})
    set(cpu ${TEST_OUT}/night_cpu_${scene})
    foreach(seed 0 7)
        add_test(NAME night_cpu_${scene}_${seed} COMMAND realtime_on_cpu ${REFERENCE_MODELS}/${night_file}.gltf ${night_pose} ${light}
            --set rt_sum=1 --set rt_bounces=16 --set seed=${seed} --frames 512 --out ${cpu}_${seed}.pfm)
        set_tests_properties(night_cpu_${scene}_${seed} PROPERTIES PROCESSORS 8 TIMEOUT 400 FIXTURES_SETUP night_cpu_${scene})
    endforeach()
    add_test(NAME night_cpu_${scene}_seeds_agree COMMAND compare_light ${cpu}_7.pfm ${cpu}_0.pfm --exposure 4 --at-most 2 --mean-within 0.005)
    set_tests_properties(night_cpu_${scene}_seeds_agree PROPERTIES FIXTURES_REQUIRED night_cpu_${scene})
    foreach(way realtime paths break_118)
        set(name night_gpu_${scene}_${way})
        vkplay_run_test(${name} CODE 0 ARGS --model ${REFERENCE_MODELS}/${night_file}.gltf --camera ${night_pose} --validate ${light}
            ${night_${way}} --screenshot ${TEST_OUT}/${name}.pfm)
        add_test(NAME ${name}_content COMMAND compare_light ${TEST_OUT}/${name}.pfm ${cpu}_0.pfm --exposure 4 --at-most 3 --mean-within 0.02)
        set_tests_properties(${name} PROPERTIES RUN_SERIAL ON TIMEOUT 400 FIXTURES_SETUP ${name})
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};night_cpu_${scene}")
    endforeach()
    set_tests_properties(night_gpu_${scene}_break_118_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()
reference_scene(night metals)
set(night_model --model ${REFERENCE_MODELS}/${night_file}.gltf)

# Nothing but sky, as the simple renderer shows it and as the path tracer does.
foreach(renderer 0 1)
    vkplay_run_test(night_gpu_sky_${renderer} CODE 0 ARGS ${night_model} --camera 0,50,0,30,35 --validate --size 640x360 ${night_sky_on}
        --set renderer=${renderer} --screenshot ${TEST_OUT}/night_gpu_sky_${renderer}.pfm)
    set_tests_properties(night_gpu_sky_${renderer} PROPERTIES FIXTURES_SETUP night_gpu_sky)
endforeach()
add_test(NAME night_gpu_sky_is_the_same COMMAND compare_light ${TEST_OUT}/night_gpu_sky_0.pfm ${TEST_OUT}/night_gpu_sky_1.pfm
    --exposure 4 --at-most 3 --mean-within 0.01)
set_tests_properties(night_gpu_sky_is_the_same PROPERTIES FIXTURES_REQUIRED night_gpu_sky)

# Night falls in the middle of the run, clouds come up, day breaks again. The
# last picture is that of a run in which it was so from the start; not if a
# changed sky goes unnoticed (119).
set(night_change ${night_model} --camera ${night_pose} --validate --size 320x180 --frames 12)
foreach(renderer 0 1)
    set(paths --set renderer=${renderer} --set samples=8 --set samples_per_frame=4)
    vkplay_run_test(night_gpu_steady_${renderer} CODE 0 ARGS ${night_change} ${paths} ${night_sky_on} --screenshot ${TEST_OUT}/night_gpu_steady_${renderer}.png)
    vkplay_run_test(night_gpu_day_${renderer} CODE 0 ARGS ${night_change} ${paths} --screenshot ${TEST_OUT}/night_gpu_day_${renderer}.png)
    vkplay_run_test(night_gpu_falls_${renderer} CODE 0 ARGS ${night_change} ${paths} --set night=1@2 --set clouds=0.5@3 --set stars=1@4 --set moon=1@4
        --screenshot ${TEST_OUT}/night_gpu_falls_${renderer}.png)
    vkplay_run_test(night_gpu_falls_unseen_${renderer} CODE 0 ARGS ${night_change} ${paths} --set break=119 --set night=1@2 --set clouds=0.5@3 --set stars=1@4
        --set moon=1@4 --screenshot ${TEST_OUT}/night_gpu_falls_unseen_${renderer}.png)
    vkplay_run_test(night_gpu_ends_${renderer} CODE 0 ARGS ${night_change} ${paths} --set night=1 --set stars=1 --set night=0@4
        --screenshot ${TEST_OUT}/night_gpu_ends_${renderer}.png)
    set_tests_properties(night_gpu_steady_${renderer} night_gpu_day_${renderer} night_gpu_falls_${renderer} night_gpu_falls_unseen_${renderer}
        night_gpu_ends_${renderer} PROPERTIES FIXTURES_SETUP night_gpu_change_${renderer})
    add_test(NAME night_gpu_falls_${renderer}_content COMMAND ${CMAKE_COMMAND} -E compare_files
        ${TEST_OUT}/night_gpu_falls_${renderer}.png ${TEST_OUT}/night_gpu_steady_${renderer}.png)
    add_test(NAME night_gpu_falls_unseen_${renderer}_content COMMAND ${CMAKE_COMMAND} -E compare_files
        ${TEST_OUT}/night_gpu_falls_unseen_${renderer}.png ${TEST_OUT}/night_gpu_steady_${renderer}.png)
    add_test(NAME night_gpu_ends_${renderer}_content COMMAND ${CMAKE_COMMAND} -E compare_files
        ${TEST_OUT}/night_gpu_ends_${renderer}.png ${TEST_OUT}/night_gpu_day_${renderer}.png)
    set_tests_properties(night_gpu_falls_${renderer}_content night_gpu_falls_unseen_${renderer}_content night_gpu_ends_${renderer}_content
        PROPERTIES FIXTURES_REQUIRED night_gpu_change_${renderer})
    set_tests_properties(night_gpu_falls_unseen_${renderer}_content PROPERTIES WILL_FAIL ON)
endforeach()

# The exact mean of real-time paths (rt_sum) begins again as well: when night falls, and when any setting changes. Of 64 frames the first 8 were
# lit otherwise. Were they still in it, the picture would be far too bright.
set(night_mean ${night_model} --camera ${night_pose} --validate --size 320x180 --set renderer=2 --set rt_sum=1 --set samples=64)
set(night_mean_steady --set night=1)
set(night_mean_falls --set night=1@8)
set(night_mean_no_sun --set sun_strength=0)
set(night_mean_sun_goes --set sun_strength=0@8)
foreach(way steady falls no_sun sun_goes)
    vkplay_run_test(night_gpu_mean_${way} CODE 0 ARGS ${night_mean} ${night_mean_${way}} --screenshot ${TEST_OUT}/night_gpu_mean_${way}.pfm)
    set_tests_properties(night_gpu_mean_${way} PROPERTIES FIXTURES_SETUP night_gpu_mean)
endforeach()
foreach(pair falls:steady sun_goes:no_sun)
    string(REPLACE ":" ";" pair ${pair})
    list(GET pair 0 way)
    list(GET pair 1 right)
    add_test(NAME night_gpu_mean_${way}_content COMMAND compare_light ${TEST_OUT}/night_gpu_mean_${way}.pfm ${TEST_OUT}/night_gpu_mean_${right}.pfm --at-most 3 --mean-within 0.02)
    set_tests_properties(night_gpu_mean_${way}_content PROPERTIES FIXTURES_REQUIRED night_gpu_mean)
endforeach()

# A photograph is the surroundings, by night too.
vkplay_run_test(night_gpu_photograph CODE 0 REGEX "night=1 is ignored" ARGS ${night_model} --camera ${night_pose} --validate --size 320x180
    --environment ${REFERENCE_MODELS}/white.hdr --set night=1 --set renderer=1 --set samples=1 --screenshot ${TEST_OUT}/night_gpu_photograph.png)
