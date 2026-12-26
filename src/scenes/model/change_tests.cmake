# Settings that change in the middle of a run, as they do when somebody uses
# the panel, and what happens when something fails there. Included from
# CMakeLists.txt.
set(change_scene --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --size 640x360 --validate
    --set tonemapper=2)

# Through all renderers and upscalers that every build has, and back: the last
# picture is that of a run in which nothing changed. (Without an upscaler no
# frame depends on earlier ones.)
vkplay_run_test(change_nothing CODE 0 ARGS ${change_scene} --frames 20 --screenshot ${TEST_OUT}/change_nothing.png)
vkplay_run_test(change_everything CODE 0 ARGS ${change_scene} --frames 20
    --set upscaler=1@2 --set scale=0.6@4 --set renderer=1@6 --set bounces=3@8 --set fast=1@9 --set renderer=2@10 --set denoise=0@12 --set renderer=0@13 --set scale=1@13
    --set upscaler=0@15 --set bounces=8@16 --screenshot ${TEST_OUT}/change_everything.png)
add_test(NAME change_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/change_nothing.png ${TEST_OUT}/change_everything.png)
set_tests_properties(change_nothing change_everything PROPERTIES FIXTURES_SETUP change)
set_tests_properties(change_leaves_no_trace PROPERTIES FIXTURES_REQUIRED change)

# What "fast" stands for follows the renderer: real-time paths chosen later are
# those of a run that began with them, bit for bit. A cut makes both begin anew.
# (Triangles in one piece are only made at the start, so both do without. And it
# begins with the G-buffer, as a window does: a picture of the path tracer takes
# at least 64 frames, and the two runs would end in different ones.)
set(change_realtime ${change_scene} --frames 8 --path cut:5,0,1.5,3.5,0,0 --set fast_triangles=0 --set fast_micromaps=0)
vkplay_run_test(change_realtime_always CODE 0 ARGS ${change_realtime} --set renderer=2 --screenshot ${TEST_OUT}/change_realtime_always.png)
vkplay_run_test(change_realtime_later CODE 0 ARGS ${change_realtime} --set renderer=2@2 --screenshot ${TEST_OUT}/change_realtime_later.png)
add_test(NAME change_realtime_is_as_fast COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/change_realtime_always.png ${TEST_OUT}/change_realtime_later.png)
set_tests_properties(change_realtime_always change_realtime_later PROPERTIES FIXTURES_SETUP change_realtime)
set_tests_properties(change_realtime_is_as_fast PROPERTIES FIXTURES_REQUIRED change_realtime)

# By day a second shader takes what lies under the open sky (others_business in realtime_paths.slang). Wanted later it gives the pictures of a run that had it from the
# start, and other ones than today's shader alone, or it would not be used at all.
set(change_open_sky --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf --camera 0.15,1.62,4,0,1 --size 320x180 --validate --frames 8 --path cut:5,0.15,1.62,4,0,1
    --set renderer=2 --set upscaler=0 --set denoise=0 --set time_of_day=12 --set day_speed=0 --set clouds=0 --set particles=1)          # as `show`; the lane has a loose contact, but no flame
vkplay_run_test(change_open_sky_always CODE 0 REGEX "a second shader takes what lies under the open sky" WITHOUT "a second shader for what lies" ARGS ${change_open_sky} --screenshot ${TEST_OUT}/change_open_sky_always.pfm)
vkplay_run_test(change_open_sky_later CODE 0 ARGS ${change_open_sky} --set rt_lamps_by_chance=0 --set rt_lamps_by_chance=1@2 --screenshot ${TEST_OUT}/change_open_sky_later.pfm)
vkplay_run_test(change_open_sky_never CODE 0 ARGS ${change_open_sky} --set rt_lamps_by_chance=0 --screenshot ${TEST_OUT}/change_open_sky_never.pfm)
set_tests_properties(change_open_sky_always change_open_sky_later change_open_sky_never PROPERTIES FIXTURES_SETUP change_open_sky TIMEOUT 240)
add_test(NAME change_open_sky_is_the_same COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/change_open_sky_always.pfm ${TEST_OUT}/change_open_sky_later.pfm)
add_test(NAME change_open_sky_is_used COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/change_open_sky_always.pfm ${TEST_OUT}/change_open_sky_never.pfm)
set_tests_properties(change_open_sky_is_the_same change_open_sky_is_used PROPERTIES FIXTURES_REQUIRED change_open_sky)
set_tests_properties(change_open_sky_is_used PROPERTIES WILL_FAIL ON)
# Whoever sits before a window does not wait for it: today's shader goes on until the other thread is done.
vkplay_run_test(change_open_sky_beside CODE 0 REGEX "a second shader for what lies under the open sky is made beside the pictures" ARGS ${change_open_sky} --set impatient=1
    --set rt_lamps_by_chance=0 --set rt_lamps_by_chance=1@2 --screenshot ${TEST_OUT}/change_open_sky_beside.pfm)

# The same with triangles in one piece where there are any: who begins with paths has them, who comes to paths later has none. Both must read equally coarse
# textures after a bounce. Until 2026-12-26 the later one read the finest, and the run above could not see it: there both did. `sharp` is how that was.
set(change_cones --model ${CMAKE_SOURCE_DIR}/assets/models/reference/mosaic.gltf --camera 1.5,1.7,2.6,28,-18 --size 160x96 --validate --frames 8 --path cut:5,1.5,1.7,2.6,28,-18
    --set fast_micromaps=0 --set upscaler=0 --set denoise=0)
vkplay_run_test(change_cones_always CODE 0 REGEX "triangles in one piece each" ARGS ${change_cones} --set renderer=2 --screenshot ${TEST_OUT}/change_cones_always.pfm)
vkplay_run_test(change_cones_later CODE 0 WITHOUT "triangles in one piece each" ARGS ${change_cones} --set renderer=2@2 --screenshot ${TEST_OUT}/change_cones_later.pfm)
vkplay_run_test(change_cones_sharp CODE 0 WITHOUT "triangles in one piece each" ARGS ${change_cones} --set renderer=2@2 --set fast_cones=0 --screenshot ${TEST_OUT}/change_cones_sharp.pfm)
set_tests_properties(change_cones_always change_cones_later change_cones_sharp PROPERTIES FIXTURES_SETUP change_cones)
add_test(NAME change_cones_are_the_same COMMAND compare_light ${TEST_OUT}/change_cones_later.pfm ${TEST_OUT}/change_cones_always.pfm --at-most 0.5 --mean-within 0.001)
add_test(NAME change_cones_without_differ COMMAND compare_light ${TEST_OUT}/change_cones_sharp.pfm ${TEST_OUT}/change_cones_always.pfm --at-most 0.5 --mean-within 0.001)
set_tests_properties(change_cones_are_the_same change_cones_without_differ PROPERTIES FIXTURES_REQUIRED change_cones)
set_tests_properties(change_cones_without_differ PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# Bloom and fog come and go without disturbing anybody: the reference goes on
# adding up. (Both runs show the reference, which has no fog, without bloom.)
set(change_sum ${change_scene} --set renderer=1 --set samples=16)
vkplay_run_test(change_sum_undisturbed CODE 0 ARGS ${change_sum} --screenshot ${TEST_OUT}/change_sum_undisturbed.png)
vkplay_run_test(change_sum_with_effects CODE 0 ARGS ${change_sum} --set bloom=0.05@6 --set fog=0.05@8 --set bloom=0@10 --set fog=0@12
    --screenshot ${TEST_OUT}/change_sum_with_effects.png)
add_test(NAME change_sum_goes_on COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/change_sum_undisturbed.png ${TEST_OUT}/change_sum_with_effects.png)
set_tests_properties(change_sum_undisturbed change_sum_with_effects PROPERTIES FIXTURES_SETUP change_sum)
set_tests_properties(change_sum_goes_on PROPERTIES FIXTURES_REQUIRED change_sum)

# The sun goes out in the last frame. Fog that has been lit by it for ten frames
# must look like fog that begins only now, bit for bit; not if it does not notice
# (171). Both runs are in the same frame since the start, or their noise would differ.
set(change_fog ${change_scene} --frames 11 --set fog_height=3)
vkplay_run_test(change_fog_begins CODE 0 ARGS ${change_fog} --set sun_strength=0 --set fog=0.15@10 --screenshot ${TEST_OUT}/change_fog_begins.png)
foreach(mistake 0 171)
    set(name change_fog_sunset_${mistake})
    vkplay_run_test(${name} CODE 0 ARGS ${change_fog} --set fog=0.15 --set sun_strength=0@10 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
    add_test(NAME ${name}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png ${TEST_OUT}/change_fog_begins.png)
    set_tests_properties(${name} change_fog_begins PROPERTIES FIXTURES_SETUP change_fog)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED change_fog)
endforeach()
set_tests_properties(change_fog_sunset_171_content PROPERTIES WILL_FAIL ON)

# The bloom comes and goes beside the fog, which must not forget its earlier
# frames for that: the last picture is that of a run without any bloom. 174: it
# begins anew, and one noisy frame follows.
vkplay_run_test(change_fog_undisturbed CODE 0 ARGS ${change_fog} --set fog=0.15 --screenshot ${TEST_OUT}/change_fog_undisturbed.png)
foreach(mistake 0 174)
    set(name change_fog_beside_bloom_${mistake})
    vkplay_run_test(${name} CODE 0 ARGS ${change_fog} --set fog=0.15 --set bloom=0.05@6 --set bloom=0@8 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
    add_test(NAME ${name}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png ${TEST_OUT}/change_fog_undisturbed.png)
    set_tests_properties(${name} change_fog_undisturbed PROPERTIES FIXTURES_SETUP change_fog_bloom)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED change_fog_bloom)
endforeach()
set_tests_properties(change_fog_beside_bloom_174_content PROPERTIES WILL_FAIL ON)

# A denoiser that was switched off for a while begins again: in the last frame
# it is the first one for both runs. Meanwhile the camera has walked on.
set(change_denoiser ${change_scene} --frames 10 --path move:0.02,0,0 --set renderer=2)
vkplay_run_test(change_denoiser_begins CODE 0 ARGS ${change_denoiser} --set denoise=0 --set denoise=1@9 --screenshot ${TEST_OUT}/change_denoiser_begins.png)
vkplay_run_test(change_denoiser_resumes CODE 0 ARGS ${change_denoiser} --set denoise=0@4 --set denoise=1@9 --screenshot ${TEST_OUT}/change_denoiser_resumes.png)
add_test(NAME change_denoiser_begins_again COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/change_denoiser_begins.png ${TEST_OUT}/change_denoiser_resumes.png)
set_tests_properties(change_denoiser_begins change_denoiser_resumes PROPERTIES FIXTURES_SETUP change_denoiser)
set_tests_properties(change_denoiser_begins_again PROPERTIES FIXTURES_REQUIRED change_denoiser)

# No memory for the images of a new upscaler in frame 3. The frames stay
# black, nothing half-made reaches the GPU, and once there is memory again the
# next change of settings brings the picture back. The run counts as failed.
vkplay_run_test(change_without_memory CODE 1 REGEX "frame 3 could not be drawn.*wrote" ARGS ${change_scene} --frames 20
    --inject-error memory --set upscaler=1@3 --set upscaler=0@8 --screenshot ${TEST_OUT}/change_without_memory.png)
add_test(NAME change_without_memory_recovers COMMAND ${CMAKE_COMMAND} -E compare_files
    ${TEST_OUT}/change_nothing.png ${TEST_OUT}/change_without_memory.png)
set_tests_properties(change_without_memory PROPERTIES FIXTURES_SETUP change_without_memory)
set_tests_properties(change_without_memory_recovers PROPERTIES FIXTURES_REQUIRED "change;change_without_memory")

# A setting that does not exist, noticed when its frame comes.
vkplay_run_test(change_unknown CODE 1 REGEX "no setting 'nonsense'" ARGS ${change_scene} --frames 5
    --set nonsense=1@3 --screenshot ${TEST_OUT}/change_unknown.png)

# NVIDIA's upscalers: from one to the other, to another quality, and what
# happens when they refuse (break=49): one black frame, then our own.
if(VKPLAY_DLSS)
    vkplay_run_test(change_dlss CODE 0 WITHOUT "${DLSS_IS_OUT}" ARGS ${change_scene} --frames 20
        --set upscaler=2 --set quality=3@4 --set render_lines=200@6 --set render_lines=0@7 --set quality=0@7 --set upscaler=1@10 --set upscaler=2@13 --set upscaler=0@16 --screenshot ${TEST_OUT}/change_dlss.png)
    vkplay_run_test(change_dlss_refuses CODE 0 REGEX "DLSS gave up" ARGS ${change_scene} --frames 20 --set upscaler=2
        --set break=49@5 --screenshot ${TEST_OUT}/change_dlss_refuses.png)
    set(names change_dlss change_dlss_refuses)
    if(VKPLAY_DLSS_RR)
        vkplay_run_test(change_dlss_rr CODE 0 WITHOUT "${DLSS_IS_OUT}" ARGS ${change_scene} --frames 20 --set renderer=1 --set upscaler=3
            --set quality=3@4 --set render_lines=135@5 --set upscaler=2@7 --set upscaler=3@9 --set render_lines=0@10 --set renderer=2@11 --set upscaler=2@13 --set renderer=0@15 --set upscaler=0@16
            --screenshot ${TEST_OUT}/change_dlss_rr.png)
        vkplay_run_test(change_dlss_rr_refuses CODE 0 REGEX "Ray Reconstruction gave up" ARGS ${change_scene} --frames 20
            --set renderer=1 --set upscaler=3 --set break=49@5 --screenshot ${TEST_OUT}/change_dlss_rr_refuses.png)
        list(APPEND names change_dlss_rr change_dlss_rr_refuses)
    endif()
    set_tests_properties(${names} PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
endif()

# Light as numbers (.pfm) when the limit on the work per frame ends the last
# frame in the middle of a sample: the furnace looked at from outside is 1
# everywhere, however many samples a pixel has had.
vkplay_run_test(change_light_in_mid_sample CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf
    --camera 0,60,0,0,60 --size 1920x1080 --validate --set renderer=1 --set samples_per_frame=4 --set furnace=1
    --screenshot ${TEST_OUT}/change_light_in_mid_sample.pfm)
add_test(NAME change_light_in_mid_sample_content COMMAND reference compare ${TEST_OUT}/change_light_in_mid_sample.pfm one)
set_tests_properties(change_light_in_mid_sample PROPERTIES FIXTURES_SETUP change_light_in_mid_sample)
set_tests_properties(change_light_in_mid_sample_content PROPERTIES FIXTURES_REQUIRED change_light_in_mid_sample)
