# Thin glass in real time. How right the reference path tracers are about it is
# asked in reference_tests.cmake; where panes are looked for, by pane_areas; what
# the loader and the structures make of them, by model_features and accel_plan.
#
# glass.gltf: a room with tinted panes, one with a picture, two in a row, a hood
# of glass over a lamp. panes.gltf: panes before a glowing wall, and others.
set(glass_room ${REFERENCE_MODELS}/glass.gltf)
set(glass_pose 0.3,1.25,2.7,6,-14)

# book-begin: glass-mean
# The mean of many frames without a filter, against the reference. It cannot be
# the same: later rays see no light that panes throw back, and all panes are smooth
# here. Seen: 6.6 of 255 with the noise of 200 frames, 3 % too dark. Mistakes: 191
# (all light passes) 10.8, 192 (no tint) 24.0, 193 (panes stop shadow rays) 21.1,
# 195 (nothing is taken from behind) 23.0, 197 (later rays forget panes) 15.4.
foreach(mistake 0 191 192 193 195 197)
    set(test glass_cpu_mean_${mistake})
    add_test(NAME ${test} COMMAND realtime_on_cpu ${glass_room} ${glass_pose} --size ${REFERENCE_SIZE} --frames 200 --exact 1
        --set rt_sum=1 --set rt_bounces=16 --set break=${mistake} --truth 1 --truth-file ${REFERENCE_PICTURES}/glass.pfm --at-most 8.5)
    set_tests_properties(${test} PROPERTIES PROCESSORS 8 TIMEOUT 900)
    if(mistake)
        set_tests_properties(${test} PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")
    endif()
endforeach()
# book-end: glass-mean

# Walking past a pane at night: the light on the floor that is seen in it lies as
# far behind it as the floor is in front. Seen: 8.0, and 12.9 if the filter looks for
# it where the pane was (196).
foreach(mistake 0 196)
    set(test glass_cpu_passing_${mistake})
    add_test(NAME ${test} COMMAND realtime_on_cpu ${glass_room} 2.0,0.6,0.45,75,-6 --size 128x72 --fov 30 --frames 21 --path move:0,0,-0.02
        --set sun_strength=0 --set sky=0 --set exposure=3.5 --set break=${mistake} --truth 1024 --at-most 10)
    set_tests_properties(${test} PROPERTIES PROCESSORS 8 TIMEOUT 900)
endforeach()
set_tests_properties(glass_cpu_passing_196 PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")

# book-begin: same-with-boxes
# Most rays never come near a pane, and boxes around the panes tell which. That
# must not change a picture: with pane_boxes=0 every ray asks. By day with the sun
# through coloured glass, and lamps behind glass at night. 198: the boxes are
# too small, and some rays do not ask although they should.
set(boxes_day --size 160x96 --frames 8 --path move:0.02,0,0 --set sun_size=0.53)
set(boxes_night --size 160x96 --frames 8 --set sun_strength=0 --set sky=0 --set fast=0)
foreach(light day night)
    foreach(case asked:0:0 boxes:1:0 break_198:1:198)
        string(REPLACE ":" ";" case ${case})
        list(GET case 0 name)
        list(GET case 1 boxes)
        list(GET case 2 mistake)
        set(test glass_cpu_boxes_${light}_${name})
        set(right ${TEST_OUT}/glass_cpu_boxes_${light}_asked.pfm)
        add_test(NAME ${test} COMMAND realtime_on_cpu ${glass_room} ${glass_pose} ${boxes_${light}} --set pane_boxes=${boxes} --set break=${mistake} --out ${TEST_OUT}/${test}.pfm)
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} PROCESSORS 4 TIMEOUT 600)
        if(boxes)
            add_test(NAME ${test}_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${test}.pfm ${right})
            set_tests_properties(${test}_same_picture PROPERTIES FIXTURES_REQUIRED "${test};glass_cpu_boxes_${light}_asked")
        endif()
    endforeach()
    set_tests_properties(glass_cpu_boxes_${light}_break_198_same_picture PROPERTIES WILL_FAIL ON)
endforeach()
# book-end: same-with-boxes

# ---- The renderer ------------------------------------------------------------
# None of these had run when they were written (2026-12-23): the numbers in them
# are those of the CPU. From harmless to demanding: glass_gpu_plates,
# glass_gpu_small, pathtrace_panes*, pathtrace_glass*, glass_gpu_signals*,
# glass_gpu_taa, glass_gpu_reconstruction, glass_gpu_selftest.
set(glass_scene --model ${glass_room} --camera ${glass_pose} --validate)

# The rasterizer still draws panes as plates.
vkplay_run_test(glass_gpu_plates CODE 0 ARGS ${glass_scene} --size 64x64 --screenshot ${TEST_OUT}/glass_gpu_plates.png)
vkplay_run_test(glass_gpu_small CODE 0 ARGS ${glass_scene} --size 64x64 --set renderer=2 --screenshot ${TEST_OUT}/glass_gpu_small.png)

# The same picture as on the CPU, noise included, before and after the filter.
foreach(case one:0:1 filtered:1:12)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 denoise)
    list(GET case 2 frames)
    set(arguments --size 160x96 --frames ${frames} --path move:0.02,0,0 --set denoise=${denoise} --set sun_size=0.53)
    set(file ${TEST_OUT}/glass_signals_${name})
    add_test(NAME glass_cpu_signals_${name} COMMAND realtime_on_cpu ${glass_room} ${glass_pose} ${arguments} --out ${file}_cpu.pfm)
    add_test(NAME glass_cpu_signals_other_${name} COMMAND realtime_on_cpu ${glass_room} ${glass_pose} ${arguments} --set seed=5 --out ${file}_other.pfm)
    vkplay_run_test(glass_gpu_signals_${name} CODE 0 ARGS ${glass_scene} --set renderer=2 ${arguments} --screenshot ${file}_gpu.pfm)
    set_tests_properties(glass_cpu_signals_${name} glass_cpu_signals_other_${name} glass_gpu_signals_${name}
        PROPERTIES FIXTURES_SETUP glass_signals_${name} TIMEOUT 300)
    add_test(NAME glass_gpu_signals_${name}_as_on_cpu COMMAND compare_light ${file}_gpu.pfm ${file}_cpu.pfm
        --better-than ${file}_other.pfm 0.4 --mean-within 0.01)
    set_tests_properties(glass_gpu_signals_${name}_as_on_cpu PROPERTIES FIXTURES_REQUIRED glass_signals_${name})
endforeach()

# The same boxes on the GPU.
foreach(boxes 0 1)
    vkplay_run_test(glass_gpu_boxes_${boxes} CODE 0 ARGS ${glass_scene} --set renderer=2 ${boxes_day} --set pane_boxes=${boxes} --screenshot ${TEST_OUT}/glass_gpu_boxes_${boxes}.png)
    set_tests_properties(glass_gpu_boxes_${boxes} PROPERTIES FIXTURES_SETUP glass_gpu_boxes)
endforeach()
add_test(NAME glass_gpu_boxes_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/glass_gpu_boxes_0.png ${TEST_OUT}/glass_gpu_boxes_1.png)
set_tests_properties(glass_gpu_boxes_same_picture PROPERTIES FIXTURES_REQUIRED glass_gpu_boxes)

# Every upscaler, the guides of Ray Reconstruction included, and every resize.
set(glass_walk ${glass_scene} --size 640x360 --frames 16 --path move:0.02,0,0 --set renderer=2)
vkplay_run_test(glass_gpu_taa CODE 0 ARGS ${glass_walk} --set upscaler=1 --set scale=0.5 --screenshot ${TEST_OUT}/glass_gpu_taa.png)
if(VKPLAY_DLSS_RR)
    vkplay_run_test(glass_gpu_reconstruction CODE 0 ARGS ${glass_walk} --set upscaler=3 --set quality=3 --screenshot ${TEST_OUT}/glass_gpu_reconstruction.png)
    set_tests_properties(glass_gpu_reconstruction PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
endif()
vkplay_run_test(glass_gpu_selftest CODE 0 ARGS --scene model --model ${glass_room} --validate --selftest --set renderer=2 --set upscaler=1 --set scale=0.6)
set_tests_properties(glass_gpu_selftest PROPERTIES RUN_SERIAL ON)
