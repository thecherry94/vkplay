# A piece of open land: wind (book, "Wind over land"), and air before far things ("Air before the hills"). Wind (base/sway.h) in the whole renderer. The parts are tested alone: sway (tables, and both shaders on the CPU). The scene is a
# piece of the land that make_land writes: squares of meadow and oaks that only lean, a bush and birches that are bent, a stone that does neither.
# After changes to buffers begin with VKPLAY_GPU=none.
set(wind_folder ${TEST_OUT}/land_patch)
add_test(NAME wind_scene_is_made COMMAND make_land patch ${wind_folder})
set_tests_properties(wind_scene_is_made PROPERTIES FIXTURES_SETUP wind_scene TIMEOUT 300)
set(wind_pose 0,1.7,11,0,2)
set(wind_scene --model ${wind_folder}/patch.gltf --validate --camera ${wind_pose} --size 640x360 --set wind=1)

function(wind_run name)
    vkplay_run_test(${name} CODE 0 ARGS ${wind_scene} ${ARGN} --screenshot ${TEST_OUT}/${name}.png)
    set_tests_properties(${name} PROPERTIES FIXTURES_REQUIRED wind_scene FIXTURES_SETUP ${name})
endfunction()

# Rays find what is drawn, in a strong wind. Of 124,000 pixels 420 lie on outlines and differ without any wind. 533: the top level is built of how
# things leant in the frame before; 163: structures stay as they were built first.
foreach(mistake 0 533 163)
    set(name wind_gpu_rays_${mistake})
    wind_run(${name} --frames 12 --set breeze=2 --set view=8 --set tonemapper=2 --set break=${mistake})
    add_test(NAME ${name}_content COMMAND check_model ${TEST_OUT}/${name}.png ${wind_pose} rays)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED ${name})
endforeach()
set_tests_properties(wind_gpu_rays_533_content wind_gpu_rays_163_content PROPERTIES WILL_FAIL ON)
# As long as grass can be bent blade by blade as well (--set blades_bend=1).
wind_run(wind_gpu_rays_blades --frames 12 --set breeze=2 --set view=8 --set tonemapper=2 --set blades_bend=1)
add_test(NAME wind_gpu_rays_blades_content COMMAND check_model ${TEST_OUT}/wind_gpu_rays_blades.png ${wind_pose} rays)
set_tests_properties(wind_gpu_rays_blades_content PROPERTIES FIXTURES_REQUIRED wind_gpu_rays_blades)

# wind_same(<a> <b> <differs>): the same to the last bit, or not.
function(wind_same a b differs)
    add_test(NAME ${a}_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${a}.png ${TEST_OUT}/${b}.png)
    set_tests_properties(${a}_same_picture PROPERTIES FIXTURES_REQUIRED "${a};${b}" WILL_FAIL ${differs})
endfunction()
# A moment looks the same however one gets there: the pose follows from the clock alone.
wind_run(wind_gpu_clock --frames 6 --set time=11.3)
wind_run(wind_gpu_jumps --frames 6 --set time=0.4 --set time=2.9@2 --set time=11.3@4)
wind_same(wind_gpu_jumps wind_gpu_clock OFF)
# When it has died down, all stands as if there had never been any, also while the clock is held.
wind_run(wind_gpu_calm --frames 12 --set time=11.3 --set wind=0)
wind_run(wind_gpu_was --frames 12 --set time=11.3 --set wind=0@6)
wind_same(wind_gpu_was wind_gpu_calm OFF)
wind_run(wind_gpu_blows --frames 12 --set time=11.3)
wind_same(wind_gpu_blows wind_gpu_calm ON)
# Cats beside the meadow: in the list of what bends, skins come before what the wind bends, and each has its own reason to rest. Rays find both where the
# rasterizer draws them; two frames under way share nothing; and whoever nobody could notice is where they should be once the camera has turned round
# (as in people_tests.cmake; 567: nobody wakes up again). Not to the last bit here: with and without wind one or two pixels beside the cats differ by one step of 255, for
# they were statues some frames ago. Without the filter, which remembers more of that. Error 0.001 at most; with the mistake 0.22.
set(cats_scene --model ${wind_folder}/patch.gltf --validate --set wind=1 --set people=1)
set(cats_pose 5,1,8,-27,-6)
function(cats_run name)
    vkplay_run_test(${name} CODE 0 REGEX "2 people in the streets" ARGS ${cats_scene} ${ARGN} --screenshot ${TEST_OUT}/${name}.png)
    set_tests_properties(${name} PROPERTIES FIXTURES_REQUIRED wind_scene FIXTURES_SETUP ${name} TIMEOUT 120)
endfunction()
cats_run(wind_cats_gpu_rays --camera ${cats_pose} --size 640x360 --frames 40 --set breeze=2 --set view=8 --set tonemapper=2)
add_test(NAME wind_cats_gpu_rays_content COMMAND check_model ${TEST_OUT}/wind_cats_gpu_rays.png ${cats_pose} rays)
set_tests_properties(wind_cats_gpu_rays_content PROPERTIES FIXTURES_REQUIRED wind_cats_gpu_rays)
cats_run(wind_cats_gpu_early --camera ${cats_pose} --size 640x360 --frames 7)
cats_run(wind_cats_gpu_late --camera ${cats_pose} --size 640x360 --frames 7 --late)
wind_same(wind_cats_gpu_late wind_cats_gpu_early OFF)
set(cats_turn --camera 0,1.2,26,180,-2 --path turn:14 --size 640x360 --frames 14 --set renderer=2 --set upscaler=1 --set denoise=0 --set sun_size=0.53)
foreach(case "always;1;0" "unseen;0;0" "break_567;0;567")
    list(GET case 0 name)
    list(GET case 1 all)
    list(GET case 2 mistake)
    set(test wind_cats_gpu_${name})
    vkplay_run_test(${test} CODE 0 REGEX "2 people in the streets" ARGS ${cats_scene} ${cats_turn} --set bend_unseen=${all} --set break=${mistake} --screenshot ${TEST_OUT}/${test}.pfm)
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED wind_scene FIXTURES_SETUP ${test} TIMEOUT 120)
    if(NOT name STREQUAL "always")
        add_test(NAME ${test}_content COMMAND compare_light ${TEST_OUT}/${test}.pfm ${TEST_OUT}/wind_cats_gpu_always.pfm --exposure 0 --at-most 0.02)
        set_tests_properties(${test}_content PROPERTIES FIXTURES_REQUIRED "${test};wind_cats_gpu_always")
    endif()
endforeach()
set_tests_properties(wind_cats_gpu_break_567_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# The exact mean of real-time paths knows one moment only, so while the wind blows it begins again in every frame. A setting that is set to what it
# is makes it begin again as well: in the last frame that must change nothing.
set(wind_mean --frames 12 --set renderer=2 --set rt_sum=1 --set samples=12)
wind_run(wind_gpu_mean ${wind_mean})
wind_run(wind_gpu_mean_anew ${wind_mean} --set rt_clamp=0@11)
wind_same(wind_gpu_mean_anew wind_gpu_mean OFF)

# Two frames under way at once share nothing by mistake.
wind_run(wind_gpu_early --frames 6)
wind_run(wind_gpu_late --frames 6 --late)
wind_same(wind_gpu_late wind_gpu_early OFF)
# View rays and paths, and no pass that does not wait for the one before. fast=1, because Mesa's driver for the processor (26.3) crashes at the slow paths' shader,
# whatever the scene.
foreach(renderer 1 2)
    vkplay_run_test(wind_gpu_waits_${renderer} CODE 0 ARGS ${wind_scene} --validate-shaders --size 320x180 --frames 6 --set view_rays=1 --set renderer=${renderer} --set fast=1 --set samples=2
        --set time_of_day=15.5 --screenshot ${TEST_OUT}/wind_gpu_waits_${renderer}.png)
    set_tests_properties(wind_gpu_waits_${renderer} PROPERTIES FIXTURES_REQUIRED wind_scene TIMEOUT 120)
endforeach()

# ---- Air before far things ----------------------------------------------------
# The same land in very hazy air, from 250 m away. Real time and the drawn picture against the path tracer, which has air on every piece of a path. On the
# processor real time was 0.28 off, without air 0.96, and 1.26 if air only takes light (540).
set(air_view --model ${wind_folder}/patch.gltf --validate --camera 0,60,250,0,-13 --size 240x136 --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set haze=1 --set exposure=1)
set(air_truth ${air_view} --set renderer=1 --set fast=1 --set samples=64)
set(air_real ${air_view} --set renderer=2 --set rt_sum=1 --set samples=64 --frames 70)
set(air_none ${air_real} --set air=0)
set(air_break_540 ${air_real} --set break=540)
set(air_drawn ${air_view} --set renderer=0)
set(air_drawn_none ${air_drawn} --set air=0)
foreach(name truth real none break_540 drawn drawn_none)
    vkplay_run_test(air_gpu_${name} CODE 0 ARGS ${air_${name}} --screenshot ${TEST_OUT}/air_gpu_${name}.pfm)
    set_tests_properties(air_gpu_${name} PROPERTIES FIXTURES_REQUIRED wind_scene FIXTURES_SETUP air_gpu TIMEOUT 120)
endforeach()
foreach(name real none break_540)
    add_test(NAME air_gpu_${name}_content COMMAND compare_light ${TEST_OUT}/air_gpu_${name}.pfm ${TEST_OUT}/air_gpu_truth.pfm --exposure -10 --at-most 0.5)
endforeach()
add_test(NAME air_gpu_drawn_content COMMAND compare_light ${TEST_OUT}/air_gpu_drawn.pfm ${TEST_OUT}/air_gpu_truth.pfm --exposure -10 --better-than ${TEST_OUT}/air_gpu_drawn_none.pfm 0.9)
set_tests_properties(air_gpu_real_content air_gpu_none_content air_gpu_break_540_content air_gpu_drawn_content PROPERTIES FIXTURES_REQUIRED air_gpu)
set_tests_properties(air_gpu_none_content air_gpu_break_540_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# And on the way from a mirror to what it shows: far.gltf is black water, polished metal beside it, and a dark wall 1.5 km behind both, pale with haze. 1000: there is no air on that way, and the wall in both is dark.
set(air_far --model ${REFERENCE_MODELS}/far.gltf --validate --camera 0,1.7,4,0,-3 --size 240x136 --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0 --set haze=0.5 --set exposure=1)
set(air_far_truth ${air_far} --set renderer=1 --set fast=1 --set samples=2048 --set samples_per_frame=16)
set(air_far_real ${air_far} --set renderer=2 --set rt_sum=1 --set samples=16)
set(air_far_break_1000 ${air_far_real} --set break=1000)
foreach(name truth real break_1000)
    vkplay_run_test(air_gpu_far_${name} CODE 0 ARGS ${air_far_${name}} --screenshot ${TEST_OUT}/air_gpu_far_${name}.pfm)
    set_tests_properties(air_gpu_far_${name} PROPERTIES FIXTURES_SETUP air_gpu_far TIMEOUT 120)
endforeach()
foreach(name real break_1000)
    add_test(NAME air_gpu_far_${name}_content COMMAND compare_light ${TEST_OUT}/air_gpu_far_${name}.pfm ${TEST_OUT}/air_gpu_far_truth.pfm --exposure -10 --at-most 2)
    set_tests_properties(air_gpu_far_${name}_content PROPERTIES FIXTURES_REQUIRED air_gpu_far)
endforeach()
set_tests_properties(air_gpu_far_break_1000_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
