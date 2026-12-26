# Shadows of moving things, kept apart from the light that is remembered for long
# (base/moving_shadows.h). Included from CMakeLists.txt after moving_tests.cmake,
# whose functions and scenes it uses. The plan of the masks: accel_plan.
#
#   moving_shadows_cpu_*      the shaders on the CPU; the lane is too much for a debug build
#   moving_shadows_gpu_*      the renderer, scenes that must stay as they were
#   trails_gpu_shadow_*       the renderer, is the light in time? (trails.cmake)
set(walker ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_walker.gltf)
set(walker_night --environment ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_sky.hdr)
list(JOIN walker_night " " walker_night_words)

# moving_shadow_on_cpu(<name> <what the program says: ok|WRONG|in time|LATE> <arguments>...)
function(moving_shadow_on_cpu name says)
    add_test(NAME moving_shadows_cpu_${name} COMMAND realtime_on_cpu ${ARGN})
    set_tests_properties(moving_shadows_cpu_${name} PROPERTIES PROCESSORS 8 TIMEOUT 900)
    if(says MATCHES "WRONG|LATE")
        set_tests_properties(moving_shadows_cpu_${name} PROPERTIES PASS_REGULAR_EXPRESSION " ${says}")
    endif()
endfunction()

# book-begin: tests
# Somebody walks past the front of the bar. How much of the change of the last 15
# frames is missing in the picture? 25 % with this, 45 % without, and 36 % if the
# memory of the shadow does not follow it (220).
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(shadow_at_bar --fov 16.4 --size 160x90 ${walker_night} --set sun_strength=0 --set exposure=1.3)
    set(in_time ${walker} 0.75,1.45,0.2,48,-15 ${shadow_at_bar} --frames 46 --set from=7 --late 16 --late-at-most 30)
    moving_shadow_on_cpu(in_time "in time" ${in_time} --set moving_shadows=1)
    moving_shadow_on_cpu(off_is_late LATE ${in_time} --set moving_shadows=0)
    moving_shadow_on_cpu(break_220 LATE ${in_time} --set moving_shadows=1 --set break=220)

    # left_at_bar(<name> <arguments>...): what is left of the light there (view 18), as a picture
    function(left_at_bar name)
        moving_shadow_on_cpu(${name} ok ${walker} ${ARGN} ${shadow_at_bar} --set moving_shadows=1 --set view=18 --out ${TEST_OUT}/moving_shadows_${name}.pfm)
        set_tests_properties(moving_shadows_cpu_${name} PROPERTIES PASS_REGULAR_EXPRESSION " 0 accesses outside a picture" FIXTURES_SETUP moving_shadows_left)
    endfunction()
    # The camera turns by five pixels per frame. One path per pixel against eight, an
    # error of 8; 221: the memory does not know that the camera turns, 14.
    set(turning 0.75,1.45,0.2,33,-15 --path turn:1 --frames 16 --set from=7.45)
    left_at_bar(turning_many ${turning} --paths 8 --set seed=2)
    left_at_bar(turning ${turning})
    left_at_bar(turning_break_221 ${turning} --set break=221)
    add_test(NAME moving_shadows_cpu_camera_is_followed COMMAND compare_light ${TEST_OUT}/moving_shadows_turning.pfm
        ${TEST_OUT}/moving_shadows_turning_many.pfm --better-than ${TEST_OUT}/moving_shadows_turning_break_221.pfm 0.75)
    # The same share of the light goes whether a filter has been at work before or, for
    # Ray Reconstruction, none. 224: pixels whose path has found nothing stay as they
    # are, and 14 % too much is left.
    set(at_rest 0.75,1.45,0.2,48,-15 --frames 20 --set from=7)
    left_at_bar(filtered ${at_rest})
    left_at_bar(raw ${at_rest} --set denoise=0)
    left_at_bar(raw_break_224 ${at_rest} --set denoise=0 --set break=224)
    foreach(case raw raw_break_224)
        add_test(NAME moving_shadows_cpu_${case}_as_filtered COMMAND compare_light ${TEST_OUT}/moving_shadows_${case}.pfm ${TEST_OUT}/moving_shadows_filtered.pfm --at-most 1)
    endforeach()
    set_tests_properties(moving_shadows_cpu_raw_break_224_as_filtered PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
    set_tests_properties(moving_shadows_cpu_camera_is_followed moving_shadows_cpu_raw_as_filtered moving_shadows_cpu_raw_break_224_as_filtered
        PROPERTIES FIXTURES_REQUIRED moving_shadows_left)
endif()

# A lamp that slides takes no light away from anybody but itself (223: it does, and
# the room gets 9 % too bright). The film against the mean of many paths.
set(shadow_of_lamps ${moving_lamps_model} 0,1.1,1,0,-10 --size 160x96 --frames 46 --set sun_strength=0 --set sky=0 --set moving_shadows=1
    --truth 200 --mean-within 0.03)
moving_shadow_on_cpu(lamps ok ${shadow_of_lamps})
moving_shadow_on_cpu(break_223 WRONG ${shadow_of_lamps} --set break=223)
# book-end: tests

# A shadow seen through a pane that lies above it, green glass that mirrors as much as
# it lets through. Nothing moves, so the picture must be the one without this feature. 226: what the
# pane mirrors gets darker with the ground behind it, and the picture is wrong by 3 times as much.
set(shadow_pane ${TEST_OUT}/shadow_pane.gltf)
file(READ ${CMAKE_SOURCE_DIR}/assets/models/moving_scene.gltf shadow_file)
string(JSON shadow_file SET "${shadow_file}" materials 6 "{\"name\": \"pane\", \"pbrMetallicRoughness\": {\"baseColorFactor\": [0.5, 0.9, 0.6, 1], \"metallicFactor\": 0, \"roughnessFactor\": 0},
    \"extensions\": {\"KHR_materials_transmission\": {\"transmissionFactor\": 1}, \"KHR_materials_ior\": {\"ior\": 2.5}}}")
string(JSON shadow_ground GET "${shadow_file}" meshes 0)
string(JSON shadow_ground SET "${shadow_ground}" primitives 0 material 6)
string(JSON shadow_file SET "${shadow_file}" meshes 8 "${shadow_ground}")
string(JSON shadow_file SET "${shadow_file}" nodes 8 "{\"name\": \"pane\", \"mesh\": 8, \"translation\": [0, 1.4, 0]}")
string(JSON shadow_file SET "${shadow_file}" nodes 4 scale "[4, 1, 3]")       # the slider: large enough for a dark shadow
string(JSON shadow_file SET "${shadow_file}" scenes 0 nodes 7 8)
file(WRITE ${shadow_pane} "${shadow_file}")
file(COPY ${CMAKE_SOURCE_DIR}/assets/models/moving_scene.bin DESTINATION ${TEST_OUT})
foreach(case together:0:0 apart:1:0 break_226:1:226)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 on)
    list(GET case 2 mistake)
    moving_shadow_on_cpu(pane_${name} ok ${shadow_pane} 0.4,2.2,-0.4,0,-48 --size 160x96 --frames 20 --paths 8 --set sun_strength=0 --set sky=0.3 --set time=1.3
        --set moving_shadows=${on} --set break=${mistake} --out ${TEST_OUT}/moving_shadows_pane_${name}.pfm)
    set_tests_properties(moving_shadows_cpu_pane_${name} PROPERTIES PASS_REGULAR_EXPRESSION " 0 accesses outside a picture" FIXTURES_SETUP moving_shadows_pane)
endforeach()
foreach(name apart break_226)
    add_test(NAME moving_shadows_cpu_pane_${name}_is_right COMMAND compare_light ${TEST_OUT}/moving_shadows_pane_${name}.pfm ${TEST_OUT}/moving_shadows_pane_together.pfm
        --at-most 0.08)
    set_tests_properties(moving_shadows_cpu_pane_${name}_is_right PROPERTIES FIXTURES_REQUIRED moving_shadows_pane)
endforeach()
set_tests_properties(moving_shadows_cpu_pane_break_226_is_right PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# ---- The renderer --------------------------------------------------------------------
# Where nothing can move, nothing changes, to the last bit.
foreach(on 0 1)
    vkplay_run_test(moving_shadows_gpu_still_${on} CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/reference/lamps.gltf --validate
        --size 320x180 --frames 8 --set renderer=2 --set upscaler=1 --set moving_shadows=${on} --screenshot ${TEST_OUT}/moving_shadows_gpu_still_${on}.png)
endforeach()
moving_same(moving_shadows_gpu_still_1 moving_shadows_gpu_still_0 0)
# Switched while it runs, with every setting that makes the images anew, fog, steam and rain.
vkplay_run_test(moving_shadows_gpu_switched CODE 0 ARGS --model ${walker} --validate ${walker_night} --camera 0.75,1.45,0.2,48,-14 --size 320x180
    --frames 16 --set sun_strength=0 --set exposure=1.3 --set renderer=2 --set upscaler=1 --set fog=0.02 --set steam=1 --set rain=0.5 --set moving_shadows=1
    --set moving_shadows=0@3 --set moving_shadows=1@5 --set scale=0.6@7 --set view=18@9 --set view=0@11 --set upscaler=0@13
    --screenshot ${TEST_OUT}/moving_shadows_gpu_switched.png)
# Ray Reconstruction refuses (49), and one frame is made black. The shadows laid over it have to wait for that; if they did not,
# validation would find a hazard and refuse the frame.
if(VKPLAY_DLSS_RR)
    vkplay_run_test(moving_shadows_gpu_refused CODE 0 REGEX "Ray Reconstruction gave up" ARGS --model ${walker} --validate-shaders ${walker_night} --camera 0.75,1.45,0.2,48,-14
        --size 320x180 --frames 8 --set sun_strength=0 --set renderer=2 --set upscaler=3 --set moving_shadows=1 --set break=49@5 --screenshot ${TEST_OUT}/moving_shadows_gpu_refused.png)
    set_tests_properties(moving_shadows_gpu_refused PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    set_property(TEST moving_shadows_gpu_refused APPEND PROPERTY FIXTURES_REQUIRED accel_plan)
endif()
set_tests_properties(moving_shadows_gpu_still_0 moving_shadows_gpu_still_1 moving_shadows_gpu_switched PROPERTIES RUN_SERIAL ON TIMEOUT 300)
set_property(TEST moving_shadows_gpu_switched APPEND PROPERTY FIXTURES_REQUIRED accel_plan)

# Among bottles and stools hardly two tiles lie in one plane, and the camera is
# shaken for the upscaler: the share must be calm there all the same. Against a mean
# of 64 frames; 225: what is close by does not count.
function(bottles_on_gpu name)
    vkplay_run_test(moving_shadows_gpu_bottles_${name} CODE 0 ARGS --model ${walker} ${walker_night} --camera 0.75,1.45,0.2,48,-14 --size 640x360
        --frames 80 --set sun_strength=0 --set exposure=1.3 --set renderer=2 --set upscaler=1 --set scale=0.667 --set animate=0 --set time=7
        --set moving_shadows=1 --set view=18 ${ARGN} --screenshot ${TEST_OUT}/moving_shadows_gpu_bottles_${name}.pfm)
    set_tests_properties(moving_shadows_gpu_bottles_${name} PROPERTIES RUN_SERIAL ON TIMEOUT 300 FIXTURES_SETUP moving_shadows_bottles)
endfunction()
bottles_on_gpu(calm --set moving_frames=64 --set seed=2)
bottles_on_gpu(right)
bottles_on_gpu(break_225 --set break=225)
add_test(NAME moving_shadows_gpu_bottles_are_calm COMMAND compare_light ${TEST_OUT}/moving_shadows_gpu_bottles_right.pfm
    ${TEST_OUT}/moving_shadows_gpu_bottles_calm.pfm --better-than ${TEST_OUT}/moving_shadows_gpu_bottles_break_225.pfm 0.8)
set_tests_properties(moving_shadows_gpu_bottles_are_calm PROPERTIES FIXTURES_REQUIRED moving_shadows_bottles)

# Only the front of the bar can be seen, while somebody's shadow glides over it.
# How many frames is its light late? 3 to 4; 220: the memory does not follow the
# shadow, more than 6; without the feature 10 to 11.
set(trails_shadow_place -DMODEL=${walker} -DPOSE=-0.6,0.8,-0.9,60,-5 "-DOPTIONS=${walker_night_words}")
set(trails_shadow_light "sun_strength=0 exposure=1.3 renderer=2")
trails(gpu_shadow_ours shadow 640x360 100 100 "upscaler=1 moving_shadows=1" SPEED 1 FROM 7 LATE 5 MISTAKES 220)
if(VKPLAY_DLSS_RR)
    # Eight films, not three: on walls that have aged the shadow is a seventh weaker, and with three the noise hid the mistake.
    trails(gpu_shadow_reconstruction shadow 640x360 100 100 "upscaler=3 quality=1 moving_shadows=1" SPEED 1 FROM 7 LATE 5 SETS 8 MISTAKES 220)
endif()
