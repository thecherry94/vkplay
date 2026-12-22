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

# The limits come from the simulated scene of taa_on_cpu, not from pictures
# of this one: check them against the first real run.
taa_view(still 96 --camera ${taa_pose})
taa_test(still 1 0 0.35 2)
taa_test(still 0.67 0 0.35 3)
taa_test(still 0.5 0 0.35 3)
taa_test(still 0.5 41 0.35 3)
taa_test(still 0.5 44 0.35 3)
taa_test(still 0.5 45 0.35 3)
taa_test(still 0.5 47 0.35 3)

# Forward and turning; every point of the ground moves another way.
taa_view(moving 40 --camera ${taa_pose} --path orbit:0.3,4)
taa_test(moving 1 0 0.75 6)
taa_test(moving 0.5 0 1.0 10)
taa_test(moving 1 40 0.75 6)

# Sideways past the post, which uncovers the wall behind it.
taa_view(uncover 24 --camera -0.4,1.2,1.5,4,-8 --path move:0.02,0,0)
taa_test(uncover 1 0 0.75 6)
taa_test(uncover 1 42 0.75 6)

# After a cut nothing of the old picture may be left: five frames later the
# picture is that of a fresh start, bit for bit.
foreach(scale 1 0.5)
    vkplay_run_test(taa_cut_${scale}_fresh CODE 0 ARGS ${taa_scene} --size 640x360 --camera 0.4,1.3,1.2,15,-8 --frames 5
        --set upscaler=1 --set scale=${scale} --screenshot ${TEST_OUT}/taa_cut_${scale}_fresh.png)
    foreach(mistake 0 43)
        set(name taa_cut_${scale}_${mistake})
        vkplay_run_test(${name} CODE 0 ARGS ${taa_scene} --size 640x360 --camera ${taa_pose} --path cut:7,0.4,1.3,1.2,15,-8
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
