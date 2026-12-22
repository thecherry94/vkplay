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

# The limits are a little above what the RTX 2000 Ada gave on 2026-12-22, as
# share/worst loss: still 0.21/0.6 (scale 1), 0.32/0.8 (0.67), 0.41/1.6 (0.5);
# moving 0.92/5.0 and 1.67/17.8; uncover 0.72/4.5. The moving camera turns 4
# degrees per frame. That our upscaler is worse there at half size than no
# anti-aliasing at full size is true, not a loose limit: motion near thin ropes
# is taken from the ropes and bends what lies behind. DLSS does better, below.
taa_view(still 96 --camera ${taa_pose})
taa_test(still 1 0 0.35 2)
taa_test(still 0.67 0 0.35 3)
taa_test(still 0.5 0 0.45 3)
taa_test(still 0.5 41 0.45 3)
taa_test(still 0.5 44 0.45 3)
taa_test(still 0.5 45 0.45 3)
taa_test(still 0.5 47 0.45 3)

# Forward and turning; every point of the ground moves another way.
taa_view(moving 40 --camera ${taa_pose} --path orbit:0.3,4)
taa_test(moving 1 0 1.0 6)
taa_test(moving 0.5 0 1.8 20)
taa_test(moving 1 40 1.0 6)

# Sideways past the post, which uncovers the wall behind it.
taa_view(uncover 24 --camera -0.4,1.2,1.5,4,-8 --path move:0.02,0,0)
taa_test(uncover 1 0 0.8 6)
taa_test(uncover 1 42 0.8 6)

# DLSS on the same views, from a quarter of the pixels (quality=3) and from all
# (0). It sharpens, and so stays further from the averaged yardstick than ours
# on a still picture; in motion it is far ahead. Measured: still 0.67/1.7 and
# 0.68/0.4, moving 0.80/6.3 and 0.72/3.4, uncover 0.78/2.0.
# Without DLSS on this machine our own takes over and `moving` fails: leave
# them out there with `ctest -LE dlss`.
if(VKPLAY_DLSS)
    foreach(case still:3:0.75:3 still:0:0.75:3 moving:3:0.9:8 moving:0:0.8:5 uncover:3:0.85:4)
        string(REPLACE ":" ";" case ${case})
        list(GET case 0 view)
        list(GET case 1 quality)
        list(GET case 2 share)
        list(GET case 3 loss)
        set(name dlss_${view}_${quality})
        vkplay_run_test(${name} CODE 0 ARGS ${taa_args_${view}} --size 640x360 --validate --set upscaler=2
            --set quality=${quality} --screenshot ${TEST_OUT}/${name}.png)
        add_test(NAME ${name}_content COMMAND check_taa ${TEST_OUT}/${name}.png ${TEST_OUT}/taa_${view}_large.png
            ${TEST_OUT}/taa_${view}_plain.png ${share} ${loss})
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name} RUN_SERIAL ON LABELS dlss TIMEOUT 120)
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};taa_${view}" LABELS dlss)
    endforeach()
endif()

# Ray Reconstruction with both renderers: runs, is really used, and validation
# has no complaint. How good the picture is gets judged once it has been seen;
# the feature by itself is judged by gpu_dlss_rr. Needs an RTX GPU as well.
if(VKPLAY_DLSS AND VKPLAY_DLSS_RR)
    foreach(renderer 0 1)
        set(name dlss_rr_renderer_${renderer})
        vkplay_run_test(${name} CODE 0 REGEX "Ray Reconstruction: performance, 320x180 to 640x360"
            ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --path move:0.01,0,0
            --size 640x360 --frames 32 --validate --set renderer=${renderer} --set upscaler=3 --set quality=3
            --set tonemapper=2 --screenshot ${TEST_OUT}/${name}.png)
        set_tests_properties(${name} PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    endforeach()
endif()

# After a cut nothing of the old picture may be left: five frames later the
# picture is that of a fresh start, bit for bit. The camera only turns: were it
# to rise as well, the depth test would refuse the old picture by itself and
# hide a forgotten reset (mistake 43).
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
    set_tests_properties(taa_cut_${scale}_43_content PROPERTIES PASS_REGULAR_EXPRESSION "differ")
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
