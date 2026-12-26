# Round things from few triangles (base/roundness.h). That the light is right is asked in reference_tests.cmake and realtime_tests.cmake (scene `round`),
# the arithmetic in roundness_on_cpu, who waits for whom in waiting_tests.cmake. Here: every way to light the G-buffer sees the same sun, as
# a picture of black and white. A sun without a size, so that no chance is in it; from above, since the sky is not the same grey in both.
set(round_view --model ${REFERENCE_MODELS}/round.gltf --camera -0.75,1.5,0.7,-28,-62 --size 480x480 --validate --set sun_size=0 --set tonemapper=2)
foreach(case drawn:0:7:0:0 paths:2:11:0:0 view_rays:2:11:1:0 flat:0:7:0:780)
    string(REPLACE ":" ";" case ${case})
    list(POP_FRONT case name renderer view view_rays mistake)
    set(test round_gpu_sun_${name})
    vkplay_run_test(${test} CODE 0 ARGS ${round_view} --set renderer=${renderer} --set view=${view} --set view_rays=${view_rays} --set break=${mistake}
        --set upscaler=0 --set denoise=0 --screenshot ${TEST_OUT}/${test}.png)
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} TIMEOUT 60)
    if(NOT name STREQUAL "drawn")
        set(right "pictures ok")
        if(mistake)
            set(right "pictures WRONG")
        endif()
        add_test(NAME ${test}_as_drawn COMMAND check_path surfaces ${TEST_OUT}/${test}.png ${TEST_OUT}/round_gpu_sun_drawn.png 0.5)
        set_tests_properties(${test}_as_drawn PROPERTIES FIXTURES_REQUIRED "${test};round_gpu_sun_drawn" PASS_REGULAR_EXPRESSION "${right}")
    endif()
endforeach()
