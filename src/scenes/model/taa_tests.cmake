# Motion vectors, jitter and temporal anti-aliasing in the real renderer.
# Included from CMakeLists.txt. The filter by itself is tested by gpu_taa and
# taa_on_cpu; here the question is whether everything is connected correctly.
#
# The yardstick is a picture four times as large each way, textures read as
# coarsely as at the normal size (mip_bias=2), averaged by check_taa.
add_executable(check_taa check_taa.cpp)
target_link_libraries(check_taa PRIVATE vkplay_base)
add_test(NAME taa_checker COMMAND check_taa --self-test
    ${CMAKE_SOURCE_DIR}/assets/models/motion_scene.gltf)

set(taa_scene --model ${CMAKE_SOURCE_DIR}/assets/models/motion_scene.gltf --set tonemapper=2)
set(taa_pose 0,1.2,1.5,4,-8)

# taa_view(<name> <frames> [camera arguments...]): the yardstick and the
# plain picture for the last of these frames.
function(taa_view name frames)
    set(taa_args_${name} ${taa_scene} --frames ${frames} ${ARGN} PARENT_SCOPE)
    vkplay_run_test(taa_${name}_large CODE 0 ARGS ${taa_scene} --frames ${frames} ${ARGN} --size 2560x1440
        --set mip_bias=2 --screenshot ${TEST_OUT}/taa_${name}_large.png)
    vkplay_run_test(taa_${name}_plain CODE 0 ARGS ${taa_scene} --frames ${frames} ${ARGN} --size 640x360
        --screenshot ${TEST_OUT}/taa_${name}_plain.png)
    set_tests_properties(taa_${name}_large taa_${name}_plain PROPERTIES FIXTURES_SETUP taa_${name})
endfunction()

# taa_test(<view> <scale> <break> <share> <loss>): 0 must pass, any other
# number is a deliberate mistake that must be refused.
function(taa_test view scale mistake share loss)
    set(name taa_${view}_${scale})
    if(mistake)
        set(name taa_break_${mistake}_${view})
    endif()
    set(file ${TEST_OUT}/${name}.png)
    vkplay_run_test(${name} CODE 0 ARGS ${taa_args_${view}} --size 640x360 --validate --set upscaler=1 --set scale=${scale}
        --set break=${mistake} --screenshot ${file})
    add_test(NAME ${name}_content COMMAND check_taa ${file} ${TEST_OUT}/taa_${view}_large.png
        ${TEST_OUT}/taa_${view}_plain.png ${share} ${loss})
    set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};taa_${view}")
    if(mistake)
        set_tests_properties(${name}_content PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
    endif()
endfunction()

# The limits are a little above what two cards gave, as share/worst loss. RTX
# 2000 Ada (2026-12-22): still 0.21/0.6 (scale 1), 0.32/0.8 (0.67), 0.41/1.6
# (0.5); moving 0.92/5.0 and 1.67/17.8; uncover 0.72/4.5. RTX 3080 (2026-12-23):
# 0.28/0.2, 0.38/0.5, 0.44/0.9; 1.02/5.9 and 1.84/18.1; 0.80/4.4. The two filter
# textures differently, which changes the yardstick most of all (book, "Motion and history"). No
# mistake below comes near: the smallest share is 1.1. The moving camera turns 4
# degrees per frame. That our upscaler is worse there at half size than no
# anti-aliasing at full size is true, not a loose limit: motion near thin ropes
# is taken from the ropes and bends what lies behind. DLSS does better, below.
taa_view(still 96 --camera ${taa_pose})
taa_test(still 1 0 0.35 2)
taa_test(still 0.67 0 0.4 3)
taa_test(still 0.5 0 0.45 3)
taa_test(still 0.5 41 0.45 3)
taa_test(still 0.5 44 0.45 3)
taa_test(still 0.5 45 0.45 3)
taa_test(still 0.5 47 0.45 3)

# Forward and turning; every point of the ground moves another way.
taa_view(moving 40 --camera ${taa_pose} --path orbit:0.3,4)
taa_test(moving 1 0 1.05 6.5)
taa_test(moving 0.5 0 1.9 20)
taa_test(moving 1 40 1.05 6.5)

# Sideways past the post, which uncovers the wall behind it.
taa_view(uncover 24 --camera -0.4,1.2,1.5,4,-8 --path move:0.02,0,0)
taa_test(uncover 1 0 0.8 6)
taa_test(uncover 1 42 0.8 6)

# DLSS on the same views, from a quarter of the pixels (quality=3) and from all
# (0). It sharpens, and so stays further from the averaged yardstick than ours
# on a still picture; in motion it is far ahead. Measured on the RTX 2000 Ada:
# still 0.67/1.7 and 0.68/0.4, moving 0.80/6.3 and 0.72/3.4, uncover 0.78/2.0; on
# the RTX 3080: 0.83/3.3 and 0.80/2.8, 0.91/6.2 and 0.83/4.4, 0.90/3.4.
# When DLSS cannot run or gives up, our own takes over, the program ends with 0,
# and `still` looks as good as before. So the log must not say that. On a
# machine without DLSS leave these tests out with `ctest -LE dlss`.
set(DLSS_IS_OUT "gave up|doing without")
if(VKPLAY_DLSS)
    foreach(case still:3:0.86:3.6 still:0:0.86:3.6 moving:3:0.95:8 moving:0:0.86:5 uncover:3:0.93:4)
        string(REPLACE ":" ";" case ${case})
        list(GET case 0 view)
        list(GET case 1 quality)
        list(GET case 2 share)
        list(GET case 3 loss)
        set(name dlss_${view}_${quality})
        vkplay_run_test(${name} CODE 0 REGEX "DLSS: [a-zA-Z ]+, [0-9x]+ to 640x360" WITHOUT "${DLSS_IS_OUT}"
            ARGS ${taa_args_${view}} --size 640x360 --validate --set upscaler=2
            --set quality=${quality} --screenshot ${TEST_OUT}/${name}.png)
        add_test(NAME ${name}_content COMMAND check_taa ${TEST_OUT}/${name}.png ${TEST_OUT}/taa_${view}_large.png
            ${TEST_OUT}/taa_${view}_plain.png ${share} ${loss})
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name} RUN_SERIAL ON LABELS dlss TIMEOUT 120)
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};taa_${view}" LABELS dlss)
    endforeach()
endif()

# Ray Reconstruction with both renderers: runs, is really used to the end, and
# validation has no complaint. The last of its 32 pictures must be close to the
# same view without it: the reference path tracer's with 256 samples, or the
# rasterizer's. An earlier picture (path tracer, 2026-12-22) was off by 0.8 % as
# a whole, 95 of 100 blocks by at most 5.1 % and the worst by 16 %, measured
# against path_on_cpu; the limits are twice to four times that. They hold on the
# RTX 2000 Ada and the RTX 3080. Mistake 25, bounces without colour, must be refused.
# The feature by itself is judged by gpu_dlss_rr. Needs an RTX GPU as well.
if(VKPLAY_DLSS AND VKPLAY_DLSS_RR)
    set(rr_scene --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --size 640x360 --validate --set tonemapper=2)
    foreach(case "0;0;ok" "1;0;ok" "1;25;WRONG")
        list(GET case 0 renderer)
        list(GET case 1 mistake)
        list(GET case 2 verdict)
        set(right dlss_rr_yardstick_${renderer})
        set(name dlss_rr_renderer_${renderer})
        if(mistake EQUAL 0)
            # Frame 31 of the moving camera, standing still.
            vkplay_run_test(${right} CODE 0 ARGS ${rr_scene} --camera 0.31,1.5,3.5,0,0 --set renderer=${renderer}
                --set samples=256 --screenshot ${TEST_OUT}/${right}.png)
            set_tests_properties(${right} PROPERTIES FIXTURES_SETUP ${right})
        else()
            string(APPEND name _break_${mistake})
        endif()
        vkplay_run_test(${name} CODE 0 REGEX "Ray Reconstruction: performance, 320x180 to 640x360" WITHOUT "${DLSS_IS_OUT}"
            ARGS ${rr_scene} --camera 0,1.5,3.5,0,0 --path move:0.01,0,0 --frames 32 --set renderer=${renderer}
            --set upscaler=3 --set quality=3 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
        add_test(NAME ${name}_content COMMAND check_path near ${TEST_OUT}/${name}.png ${TEST_OUT}/${right}.png ${NEAR_LIMITS})
        set_tests_properties(${right} ${name} PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};${right}" LABELS dlss
            PASS_REGULAR_EXPRESSION "pictures ${verdict}")
    endforeach()

    # So many lines, which none of its modes offers (render_lines, upscaler_set_up): it takes the size, and its picture is the same view.
    vkplay_run_test(dlss_rr_lines CODE 0 REGEX "Ray Reconstruction: performance, 240x135 to 640x360" WITHOUT "${DLSS_IS_OUT}|refuses"
        ARGS ${rr_scene} --camera 0,1.5,3.5,0,0 --path move:0.01,0,0 --frames 60 --set renderer=1 --set upscaler=3 --set quality=1 --set render_lines=135
        --screenshot ${TEST_OUT}/dlss_rr_lines.png)
    add_test(NAME dlss_rr_lines_content COMMAND check_path near ${TEST_OUT}/dlss_rr_lines.png ${TEST_OUT}/dlss_rr_yardstick_lines.png ${NEAR_LIMITS})
    vkplay_run_test(dlss_rr_yardstick_lines CODE 0 ARGS ${rr_scene} --camera 0.59,1.5,3.5,0,0 --set renderer=1 --set samples=256 --screenshot ${TEST_OUT}/dlss_rr_yardstick_lines.png)
    vkplay_run_test(dlss_lines CODE 0 REGEX "DLSS: performance, 240x135 to 640x360" WITHOUT "${DLSS_IS_OUT}|refuses"
        ARGS ${rr_scene} --camera 0,1.5,3.5,0,0 --set upscaler=2 --set quality=1 --set render_lines=135 --frames 32 --screenshot ${TEST_OUT}/dlss_lines.png)
    set_tests_properties(dlss_rr_lines dlss_rr_yardstick_lines PROPERTIES FIXTURES_SETUP dlss_rr_lines)
    set_tests_properties(dlss_rr_lines dlss_rr_yardstick_lines dlss_lines PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    set_tests_properties(dlss_rr_lines_content PROPERTIES FIXTURES_REQUIRED dlss_rr_lines LABELS dlss PASS_REGULAR_EXPRESSION "pictures ok")
endif()

# After a cut nothing of the old picture may be left: five frames later the
# picture is that of a fresh start, bit for bit.
foreach(scale 1 0.5)
    vkplay_run_test(taa_cut_${scale}_fresh CODE 0 ARGS ${taa_scene} --size 640x360 --camera 0,1.2,1.5,15,-8 --frames 5
        --set upscaler=1 --set scale=${scale} --screenshot ${TEST_OUT}/taa_cut_${scale}_fresh.png)
    foreach(mistake 0 43)
        set(name taa_cut_${scale}_${mistake})
        vkplay_run_test(${name} CODE 0 ARGS ${taa_scene} --size 640x360 --camera ${taa_pose} --path cut:7,0,1.2,1.5,15,-8
            --frames 12 --set upscaler=1 --set scale=${scale} --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
        add_test(NAME ${name}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png
            ${TEST_OUT}/taa_cut_${scale}_fresh.png)
        set_tests_properties(${name} taa_cut_${scale}_fresh PROPERTIES FIXTURES_SETUP taa_cut_${scale})
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED taa_cut_${scale})
    endforeach()
    # compare_files says so with its exit code alone; it prints nothing.
    set_tests_properties(taa_cut_${scale}_43_content PROPERTIES WILL_FAIL ON)
endforeach()

# Rays from the shifted picture must still meet what was drawn there, and
# not when they are left unshifted.
foreach(mistake 0 46)
    set(name taa_rays_${mistake})
    vkplay_run_test(${name} CODE 0 ARGS --scene model --validate --camera ${MODEL_POSE} --set view=8 --set tonemapper=2
        --set upscaler=1 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
    add_test(NAME ${name}_content COMMAND check_model ${TEST_OUT}/${name}.png ${MODEL_POSE} rays)
    set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED ${name})
endforeach()
set_tests_properties(taa_rays_46_content PROPERTIES PASS_REGULAR_EXPRESSION "no area where rays and rasterizer disagree")

# Without an upscaler the scale means nothing and the picture is the old one.
vkplay_run_test(taa_off CODE 0 ARGS --scene model --validate --camera ${MODEL_POSE} --set upscaler=0 --set scale=0.5
    --screenshot ${TEST_OUT}/taa_off.png)
add_test(NAME taa_off_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/taa_off.png ${TEST_OUT}/model_lit.png)
set_tests_properties(taa_off PROPERTIES FIXTURES_SETUP taa_off)
set_tests_properties(taa_off_same_picture PROPERTIES FIXTURES_REQUIRED "taa_off;model_lit_png")

# Its images through every resize.
vkplay_run_test(taa_selftest CODE 0 ARGS --scene model --validate --selftest --set upscaler=1 --set scale=0.6)
set_tests_properties(taa_selftest PROPERTIES RUN_SERIAL ON)
