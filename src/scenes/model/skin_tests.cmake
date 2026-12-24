# Meshes bent by joints (assets/models/skin_scene.gltf), in every renderer.
# Included after moving_tests.cmake. The parts are tested alone: skin (loading,
# arithmetic, the shader on the CPU, the plan for the structures), gpu_skin (the
# compute pass, read back), gpu_accel_skins (structures and rays).
#
# skin_scene_posed.gltf is the exact answer: the same scene after 1.3 seconds,
# worked out in double precision by tools/make_motion_scene, without joints.
# From harmless to demanding: gpu_skin, gpu_accel_skins, skins_gpu_small,
# skins_gpu_rays_*, path_gpu_skins*, skins_gpu_frames*, skins_gpu_sum,
# skins_gpu_dlss, skins_gpu_reconstruction, skins_gpu_selftest.
set(skin_model ${CMAKE_SOURCE_DIR}/assets/models/skin_scene.gltf)
set(skin_pose 0,1.3,0.9,0,-6)
set(skin_scene --model ${skin_model} --validate --camera ${skin_pose})
vkplay_run_test(skins_gpu_small CODE 0 ARGS ${skin_scene} --size 64x64 --screenshot ${TEST_OUT}/skins_gpu_small.png)

# Rays find what the rasterizer draws, while everything bends: 40 frames, so
# with refits and one build anew. 163: structures stay as they were built first.
foreach(case "running;0;--set;refits=30" "always_new;0;--set;refits=1" "break_163;163")
    list(POP_FRONT case name mistake)
    set(file ${TEST_OUT}/skins_gpu_rays_${name}.png)
    vkplay_run_test(skins_gpu_rays_${name} CODE 0 ARGS ${skin_scene} ${case} --frames 40 --set view=8 --set tonemapper=2 --set break=${mistake} --screenshot ${file})
    add_test(NAME skins_gpu_rays_${name}_content COMMAND check_model ${file} ${skin_pose} rays)
    set_tests_properties(skins_gpu_rays_${name} PROPERTIES FIXTURES_SETUP skins_gpu_rays_${name})
    set_tests_properties(skins_gpu_rays_${name}_content PROPERTIES FIXTURES_REQUIRED skins_gpu_rays_${name})
endforeach()
set_tests_properties(skins_gpu_rays_break_163_content PROPERTIES WILL_FAIL ON)

# book-begin: posed
# Path traced at 1.3 seconds, against the posed scene with the same random
# numbers. Of 57600 pixels one differed on the CPU. The mistakes: 160 no inverse
# bind matrices, 161 normals not turned, 165 triangles in one piece as they were
# loaded.
set(skin_light --camera ${skin_pose} --size 160x96 --set sun_size=0.53 --set samples=64)
foreach(device cpu gpu)
    foreach(case "posed;0;0" "slow;0;0" "fast;1;0" "break_160;0;160" "break_161;0;161" "break_165;1;165")
        list(GET case 0 name)
        list(GET case 1 fast)
        list(GET case 2 mistake)
        set(test path_${device}_skins_${name})
        set(model ${skin_model})
        set(settings ${skin_light} --set time=1.3)
        if(name STREQUAL "posed")
            set(model ${CMAKE_SOURCE_DIR}/assets/models/skin_scene_posed.gltf)
            set(settings ${skin_light})
        endif()
        list(APPEND settings --set fast=${fast} --set fast_cones=0 --set break=${mistake})
        if(device STREQUAL "cpu")
            list(REMOVE_AT settings 0)      # path_on_cpu takes the camera and the picture without names
            list(POP_FRONT settings pose)
            add_test(NAME ${test} COMMAND path_on_cpu ${model} ${pose} ${TEST_OUT}/${test}.pfm ${settings})
        else()
            vkplay_run_test(${test} CODE 0 ARGS --model ${model} --validate ${settings} --set renderer=1 --screenshot ${TEST_OUT}/${test}.pfm)
        endif()
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} TIMEOUT 300)
        if(name STREQUAL "posed")
            continue()
        endif()
        add_test(NAME ${test}_as_posed COMMAND compare_light ${TEST_OUT}/${test}.pfm ${TEST_OUT}/path_${device}_skins_posed.pfm --at-most 0.5)
        set_tests_properties(${test}_as_posed PROPERTIES FIXTURES_REQUIRED "${test};path_${device}_skins_posed")
        if(mistake)
            set_tests_properties(${test}_as_posed PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
        endif()
    endforeach()
endforeach()
# book-end: posed

# Frames in the mean, as moving_*_frames in moving_tests.cmake: do the filters
# know how each vertex has come? Two runs with other random numbers differ by
# 0.65 on the CPU, with the ways forgotten (162) by 8.5. Seen from above, without
# the flag: at the rims of its holes the rasterizer, which reads textures
# filtered, and the rays on the CPU, which do not, see different things.
set(skin_frames 0,2.4,0.9,0,-40 --size 256x144 --frames 24 --set view=15 --set sun_size=0.53 --set fast_roulette=0)
add_test(NAME skins_cpu_frames COMMAND realtime_on_cpu ${skin_model} ${skin_frames} --out ${TEST_OUT}/skins_cpu_frames.pfm)
set_tests_properties(skins_cpu_frames PROPERTIES FIXTURES_SETUP skins_cpu_frames TIMEOUT 300)
foreach(mistake 0 162)
    foreach(device cpu gpu)
        set(name skins_${device}_frames_${mistake})
        if(device STREQUAL "cpu")
            add_test(NAME ${name} COMMAND realtime_on_cpu ${skin_model} ${skin_frames} --set seed=5 --set break=${mistake} --out ${TEST_OUT}/${name}.pfm)
        else()
            vkplay_run_test(${name} CODE 0 ARGS --model ${skin_model} --validate --camera ${skin_frames} --set renderer=2 --set seed=5
                --set break=${mistake} --screenshot ${TEST_OUT}/${name}.pfm)
        endif()
        add_test(NAME ${name}_content COMMAND compare_light ${TEST_OUT}/${name}.pfm ${TEST_OUT}/skins_cpu_frames.pfm --at-most ${moving_limit_${device}})
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name} TIMEOUT 300)
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};skins_cpu_frames")
        if(mistake)
            set_tests_properties(${name}_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
        endif()
    endforeach()
endforeach()

# Held still in the middle of a run, the reference adds up as if it had been so
# from the start.
set(skin_sum ${skin_scene} --size 320x180 --frames 12 --set renderer=1 --set samples=16 --set samples_per_frame=4)
vkplay_run_test(skins_gpu_sum CODE 0 ARGS ${skin_sum} --set time=1.3 --screenshot ${TEST_OUT}/skins_gpu_sum.png)
vkplay_run_test(skins_gpu_sum_later CODE 0 ARGS ${skin_sum} --set time=0.4 --set time=1.3@3 --set refits=1 --screenshot ${TEST_OUT}/skins_gpu_sum_later.png)
moving_same(skins_gpu_sum_later skins_gpu_sum 0)

# book-begin: in-flight
# Two frames in flight: the CPU writes the next one while the GPU draws this one.
# --late sends each frame only when the next is recorded, so if they shared any
# memory, every frame would show it. The picture must stay the same to the last
# bit. `again` is the same run twice: if that differs already, the machine does
# not repeat itself and the others say nothing. 166: one list of joints for all
# frames; it reads the right kind of numbers, only those of the next frame.
# What the skins wait for on the GPU is checked without one: frames_in_flight.
set(skin_flight ${skin_scene} --size 640x360 --frames 12 --set renderer=2 --set upscaler=1)
foreach(case "usual;0" "again;0" "late;0;--late" "late_break_166;166;--late")
    list(POP_FRONT case name mistake)
    vkplay_run_test(skins_gpu_flight_${name} CODE 0 ARGS ${skin_flight} ${case} --set break=${mistake} --screenshot ${TEST_OUT}/skins_gpu_flight_${name}.png)
    if(NOT name STREQUAL "usual")
        moving_same(skins_gpu_flight_${name} skins_gpu_flight_usual ${mistake})
    endif()
endforeach()
# And everything at once that writes something in every frame: a walker, lamps
# that sway, steam, fog, bloom, an eye that adapts; and the reference.
set(lane ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
set(lane_flight --model ${lane}/night_alley_walker.gltf --environment ${lane}/night_sky.hdr --validate --camera 0.1,1.15,4.9,0,-4 --size 640x360
    --set sun_strength=0 --set exposure=1.3 --set steam=1 --set fog=0.02 --set bloom=0.05 --set auto_exposure=1)
foreach(renderer 1 2)
    foreach(case "usual" "late;--late")
        list(POP_FRONT case name)
        set(name lane_gpu_flight_${renderer}_${name})
        vkplay_run_test(${name} CODE 0 ARGS ${lane_flight} ${case} --frames 8 --set renderer=${renderer} --set samples=8 --screenshot ${TEST_OUT}/${name}.png)
        set_tests_properties(${name} PROPERTIES TIMEOUT 300)
    endforeach()
    moving_same(lane_gpu_flight_${renderer}_late lane_gpu_flight_${renderer}_usual 0)
endforeach()
# book-end: in-flight

if(VKPLAY_DLSS)
    foreach(upscaler 2 3)
        set(name skins_gpu_dlss)
        if(upscaler EQUAL 3)
            set(name skins_gpu_reconstruction)
        endif()
        if(upscaler EQUAL 2 OR VKPLAY_DLSS_RR)
            vkplay_run_test(${name} CODE 0 ARGS ${skin_scene} --size 640x360 --frames 16 --set renderer=2 --set upscaler=${upscaler} --set quality=3
                --screenshot ${TEST_OUT}/${name}.png)
            set_tests_properties(${name} PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
        endif()
    endforeach()
endif()
vkplay_run_test(skins_gpu_selftest CODE 0 ARGS --scene model --model ${skin_model} --validate --selftest --set renderer=2 --set upscaler=1 --set scale=0.6)
set_tests_properties(skins_gpu_selftest PROPERTIES RUN_SERIAL ON)

# Never before everything that can be checked without a GPU has been found right.
get_property(tests DIRECTORY PROPERTY TESTS)
foreach(test ${tests})
    if(test MATCHES "^(skins_gpu_|path_gpu_skins|lane_gpu_flight)" AND NOT test MATCHES "(_content|_same_picture|_as_posed)$")
        set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED accel_plan)
    endif()
endforeach()
