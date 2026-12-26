# Bloom, automatic exposure, white balance and tone by area in the renderer. Included from CMakeLists.txt.
# bloom_on_cpu and auto_exposure_on_cpu test the shaders without a GPU,
# gpu_bloom and gpu_auto_exposure the modules by themselves; here the question
# is whether they are connected correctly. camera_on_cpu calculates from the
# renderer's light what its picture has to be.
set(lens_scene --scene model --validate --camera ${MODEL_POSE} --size 1283x717)
# The same things by night, in the light that clouds throw back over a town: 0.9 stops warmer than white.
set(lens_night_scene ${lens_scene} --set night=1 --set city=5 --set clouds=1 --set sky=30)
vkplay_run_test(lens_gpu_light CODE 0 ARGS ${lens_scene} --screenshot ${TEST_OUT}/lens_gpu_light.pfm)
vkplay_run_test(lens_gpu_night_light CODE 0 ARGS ${lens_night_scene} --screenshot ${TEST_OUT}/lens_gpu_night_light.pfm)
set_tests_properties(lens_gpu_light PROPERTIES FIXTURES_SETUP lens_gpu_light)
set_tests_properties(lens_gpu_night_light PROPERTIES FIXTURES_SETUP lens_gpu_night_light)
# In the second light if the name begins with night_.
# lens_test(<name> <renderer's settings> <camera_on_cpu's arguments> [WRONG])
function(lens_test name settings arguments)
    list(TRANSFORM settings PREPEND "--set;")
    set(scene ${lens_scene})
    set(light lens_gpu_light)
    if(name MATCHES "^night_")
        set(scene ${lens_night_scene})
        set(light lens_gpu_night_light)
    endif()
    vkplay_run_test(lens_gpu_${name} CODE 0 ARGS ${scene} ${settings} --screenshot ${TEST_OUT}/lens_gpu_${name}.png)
    add_test(NAME lens_gpu_${name}_content COMMAND camera_on_cpu ${TEST_OUT}/${light}.pfm ${arguments} --compare ${TEST_OUT}/lens_gpu_${name}.png)
    set_tests_properties(lens_gpu_${name} PROPERTIES FIXTURES_SETUP lens_gpu_${name})
    set_tests_properties(lens_gpu_${name}_content PROPERTIES FIXTURES_REQUIRED "${light};lens_gpu_${name}")
    if(ARGN)
        set_tests_properties(lens_gpu_${name}_content PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
    endif()
endfunction()
lens_test(off "bloom=0;auto_exposure=0" "")
lens_test(bloom "bloom=0.1;bloom_width=0.7" "--bloom;0.1;--width;0.7")
lens_test(auto "auto_exposure=1;exposure=0.5" "--auto;0.8;--exposure;0.5")
lens_test(both "auto_exposure=1;exposure_strength=1;bloom=0.05" "--auto;1;--bloom;0.05")
lens_test(local "local_tone=0.5;tone_by_sun=0;exposure=1.5" "--local;0.5;--exposure;1.5")
lens_test(local_by_day "local_tone=0.5;exposure=1.5" "--local;0.5;--sun;36.39;--exposure;1.5")
lens_test(local_auto "local_tone=0.5;tone_by_sun=0;auto_exposure=1;exposure=1;bloom=0.05;tonemapper=4" "--local;0.5;--auto;0.8;--exposure;1;--bloom;0.05;--tonemapper;4")
lens_test(local_unexposed "local_tone=0.5;tone_by_sun=0;exposure=1.5;break=665" "--local;0.5;--exposure;1.5" WRONG)
lens_test(break_672 "local_tone=0.5;exposure=1.5;break=672" "--local;0.5;--sun;36.39;--exposure;1.5" WRONG)
lens_test(night_local "local_tone=0.5;exposure=-3" "--local;0.5;--sun;-90;--exposure;-3")
lens_test(night_white "white_balance=0.8;exposure=-3" "--white;0.8;--exposure;-3")
lens_test(night_white_all "white_balance=0.8;local_tone=0.5;tone_by_sun=0;auto_exposure=1;bloom=0.05;tonemapper=4" "--white;0.8;--local;0.5;--auto;0.8;--bloom;0.05;--tonemapper;4")
lens_test(night_white_missing "white_balance=0.8;exposure=-3" "--exposure;-3" WRONG)
lens_test(night_break_678 "white_balance=0.8;local_tone=0.5;tone_by_sun=0;exposure=-3;break=678" "--white;0.8;--local;0.5;--exposure;-3" WRONG)
lens_test(break_110 "bloom=0.1;bloom_width=0.7;break=110" "--bloom;0.1;--width;0.7" WRONG)

# Switched on and off again they leave no trace.
vkplay_run_test(lens_gpu_was_on CODE 0 ARGS ${lens_scene} --frames 12 --set bloom=0.2@2 --set auto_exposure=1@3 --set local_tone=0.5@4 --set white_balance=0.4@5 --set bloom=0@6
    --set auto_exposure=0@7 --set local_tone=0@8 --set white_balance=0@9 --screenshot ${TEST_OUT}/lens_gpu_was_on.png)
add_test(NAME lens_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/lens_gpu_was_on.png ${TEST_OUT}/lens_gpu_off.png)
set_tests_properties(lens_gpu_was_on PROPERTIES FIXTURES_SETUP lens_gpu_was_on)
set_tests_properties(lens_gpu_leaves_no_trace PROPERTIES FIXTURES_REQUIRED "lens_gpu_was_on;lens_gpu_off")

# After a cut to somewhere else the exposure is that of a fresh start, bit for
# bit; not if it is not told (115).
vkplay_run_test(lens_gpu_cut_fresh CODE 0 ARGS --scene model --validate --size 640x360 --camera 0,1.5,7,0,60 --frames 1
    --set auto_exposure=1 --set local_tone=0.5 --set white_balance=0.4 --screenshot ${TEST_OUT}/lens_gpu_cut_fresh.png)
foreach(mistake 0 115)
    set(name lens_gpu_cut_${mistake})
    vkplay_run_test(${name} CODE 0 ARGS --scene model --validate --size 640x360 --camera 0,1.5,7,0,-60 --path cut:7,0,1.5,7,0,60
        --frames 8 --set auto_exposure=1 --set local_tone=0.5 --set white_balance=0.4 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
    add_test(NAME ${name}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png ${TEST_OUT}/lens_gpu_cut_fresh.png)
    set_tests_properties(${name} lens_gpu_cut_fresh PROPERTIES FIXTURES_SETUP lens_gpu_cut)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED lens_gpu_cut)
endforeach()
set_tests_properties(lens_gpu_cut_115_content PROPERTIES WILL_FAIL ON)

# With an upscaler, and through every resize.
vkplay_run_test(lens_gpu_selftest CODE 0 ARGS --scene model --validate --selftest --set upscaler=1 --set scale=0.6 --set bloom=0.05
    --set auto_exposure=1 --set local_tone=0.5 --set white_balance=0.4)
set_tests_properties(lens_gpu_selftest PROPERTIES RUN_SERIAL ON)
