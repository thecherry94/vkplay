# Things that move by themselves (assets/models/moving_scene.gltf), in every
# renderer. Included from CMakeLists.txt after the other tests, whose checkers
# it uses. The parts are tested without a GPU: animation, moving_things,
# moving_hits, taa_on_cpu, denoiser_on_cpu. Here the question is whether the
# whole does the same.
#
#   moving_cpu_*, path_cpu_moving*    the same shaders on the CPU
#   gpu_accel_moving                  rays alone, see base/tests/test_accel.cpp
#   moving_gpu_*, path_gpu_moving*    the renderer
# From harmless to demanding: gpu_accel_moving, moving_gpu_small,
# moving_gpu_rays_*, moving_gpu_clock*, moving_gpu_culling*, path_gpu_moving*,
# moving_gpu_sum*, moving_gpu_light, moving_gpu_lamps*, moving_gpu_frames*, moving_gpu_slat*, taa_things*,
# moving_gpu_dlss*, moving_gpu_reconstruction, moving_gpu_lane, moving_gpu_selftest,
# trails_gpu_* (9 to 12 runs each).
set(moving_model ${CMAKE_SOURCE_DIR}/assets/models/moving_scene.gltf)
set(moving_pose 0.3,1.3,0.6,0,-6)
set(moving_scene --model ${moving_model} --validate --camera ${moving_pose})

# moving_same(<name> <right picture> <mistake or 0>): the pictures
# <right picture>.png and <name>.png must be the same to the last bit, or not
# if there is a mistake in the second.
function(moving_same name right mistake)
    add_test(NAME ${name}_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png ${TEST_OUT}/${right}.png)
    set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
    set_tests_properties(${right} PROPERTIES FIXTURES_SETUP ${right})
    set_tests_properties(${name}_same_picture PROPERTIES FIXTURES_REQUIRED "${name};${right}")
    if(mistake)
        set_tests_properties(${name}_same_picture PROPERTIES WILL_FAIL ON)
    endif()
endfunction()

# The first to run: 64x64 pixels, three frames.
vkplay_run_test(moving_gpu_small CODE 0 ARGS ${moving_scene} --size 64x64 --screenshot ${TEST_OUT}/moving_gpu_small.png)

# ---- Rays find what the rasterizer draws -------------------------------------
# While everything moves, and at a moment at which one object is its own mirror
# image. 100: rays look where things were a frame ago.
foreach(case "running;0;--frames;40" "mirrored;0;--set;time=2.2" "break_100;100;--frames;40")
    list(POP_FRONT case name mistake)
    set(file ${TEST_OUT}/moving_gpu_rays_${name}.png)
    vkplay_run_test(moving_gpu_rays_${name} CODE 0 ARGS ${moving_scene} ${case} --set view=8 --set tonemapper=2
        --set break=${mistake} --screenshot ${file})
    add_test(NAME moving_gpu_rays_${name}_content COMMAND check_model ${file} ${moving_pose} rays)
    set_tests_properties(moving_gpu_rays_${name} PROPERTIES FIXTURES_SETUP moving_gpu_rays_${name})
    set_tests_properties(moving_gpu_rays_${name}_content PROPERTIES FIXTURES_REQUIRED moving_gpu_rays_${name})
endforeach()
set_tests_properties(moving_gpu_rays_break_100_content PROPERTIES PASS_REGULAR_EXPRESSION "FAIL no area where rays and rasterizer disagree")

# ---- The clock ------------------------------------------------------------------
# A moment looks the same however one gets there.
vkplay_run_test(moving_gpu_clock CODE 0 ARGS ${moving_scene} --size 640x360 --frames 6 --set time=1.3
    --screenshot ${TEST_OUT}/moving_gpu_clock.png)
vkplay_run_test(moving_gpu_clock_jumps CODE 0 ARGS ${moving_scene} --size 640x360 --frames 6 --set time=0.4 --set time=2.9@2
    --set time=1.3@4 --screenshot ${TEST_OUT}/moving_gpu_clock_jumps.png)
moving_same(moving_gpu_clock_jumps moving_gpu_clock 0)
vkplay_run_test(moving_gpu_clock_start CODE 0 ARGS ${moving_scene} --size 640x360 --frames 6 --set time=0
    --screenshot ${TEST_OUT}/moving_gpu_clock_start.png)
vkplay_run_test(moving_gpu_clock_stopped CODE 0 ARGS ${moving_scene} --size 640x360 --frames 6 --set animate=0
    --screenshot ${TEST_OUT}/moving_gpu_clock_stopped.png)
moving_same(moving_gpu_clock_stopped moving_gpu_clock_start 0)

# ---- What is out of view ----------------------------------------------------------
# At 2 s the slider is right in front of this camera; where it began is out of
# view. 103: the boxes stay where they were, and it is skipped.
foreach(case all:0:0 seen:1:0 break_103:1:103)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 culling)
    list(GET case 2 mistake)
    vkplay_run_test(moving_gpu_culling_${name} CODE 0 ARGS --model ${moving_model} --validate --camera 1.8,0.5,-1,0,0
        --size 640x360 --set time=2 --set culling=${culling} --set break=${mistake} --screenshot ${TEST_OUT}/moving_gpu_culling_${name}.png)
    if(NOT name STREQUAL "all")
        moving_same(moving_gpu_culling_${name} moving_gpu_culling_all ${mistake})
    endif()
endforeach()

# ---- The reference path tracer ----------------------------------------------------
# With the clock held: the renderer against the CPU, and triangles in one
# piece, which moving things have to be placed at the hit (104: they are not),
# against triangles looked up in the ordinary way.
set(PATH_MOVING "moving_scene;${moving_pose}")
set(moment time=1.3 exposure=-1 samples=64)
path_picture(moving PATH_MOVING "cpu;gpu" 160x96 ${moment} seed=1)
path_picture(moving_fast PATH_MOVING "cpu;gpu" 160x96 ${moment} seed=2 fast=1)
path_picture(moving_break_104 PATH_MOVING "cpu;gpu" 160x96 ${moment} seed=2 fast=1 break=104)
path_judge(path_cpu_moving_fast_as_reference ok same cpu:moving cpu:moving_fast)
path_judge(path_cpu_moving_break_104_is_caught WRONG same cpu:moving cpu:moving_break_104)
path_judge(path_gpu_moving_fast_as_reference ok same gpu:moving gpu:moving_fast)
path_judge(path_gpu_moving_break_104_is_caught WRONG same gpu:moving gpu:moving_break_104)
path_judge(path_gpu_moving_as_on_cpu ok same cpu:moving gpu:moving_fast)

# Two lamps, one of which has slid away from where the file has it. Whether
# paths choose lamps or find them by chance, the light is the same. 109: the
# list of base/light_list.h has it at its first place, so light comes from where
# there is nothing.
set(PATH_LAMPS "moving_lamps;0,1.1,1,0,-10")
set(two_lamps time=1.3 sky=0 sun_strength=0 bounces=3 samples=256 exposure=1)
path_picture(moving_lamps_chance PATH_LAMPS "cpu;gpu" 160x96 ${two_lamps} seed=1 lights=0)
path_picture(moving_lamps PATH_LAMPS "cpu;gpu" 160x96 ${two_lamps} seed=2)
path_picture(moving_lamps_fast PATH_LAMPS "cpu;gpu" 160x96 ${two_lamps} seed=3 fast=1)
path_picture(moving_lamps_break_109 PATH_LAMPS "cpu;gpu" 160x96 ${two_lamps} seed=2 break=109)
foreach(device cpu gpu)
    path_judge(path_${device}_moving_lamps_as_by_chance ok same ${device}:moving_lamps_chance ${device}:moving_lamps)
    path_judge(path_${device}_moving_lamps_fast_as_by_chance ok same ${device}:moving_lamps_chance ${device}:moving_lamps_fast)
    path_judge(path_${device}_moving_lamps_break_109_is_caught WRONG same ${device}:moving_lamps_chance ${device}:moving_lamps_break_109)
endforeach()

# The night lane, three seconds into the wind and lit by its lamps alone: the
# large file as the renderer has it, with 76 of 917 instances that can move.
# 104 as above. This does not see whether the moment is right: in the wind a
# thing moves by less than a pixel here. trails_gpu_lane_* would notice.
set(PATH_LANE "night_alley/night_alley_moving;0.3,1.5,-3.6,8,24")
set(lane_light sky=0 sun_strength=0 bounces=3 samples=64 exposure=1.3)
path_picture(moving_lane PATH_LANE "cpu;gpu" 160x96 ${lane_light} time=3 seed=1)
path_picture(moving_lane_fast PATH_LANE "cpu;gpu" 160x96 ${lane_light} time=3 seed=2 fast=1)
path_picture(moving_lane_break_104 PATH_LANE "cpu;gpu" 160x96 ${lane_light} time=3 seed=2 fast=1 break=104)
path_judge(path_cpu_moving_lane_fast_as_reference ok same cpu:moving_lane cpu:moving_lane_fast)
path_judge(path_cpu_moving_lane_break_104_is_caught WRONG same cpu:moving_lane cpu:moving_lane_break_104)
path_judge(path_gpu_moving_lane_as_on_cpu ok same cpu:moving_lane gpu:moving_lane)
path_judge(path_gpu_moving_lane_fast_as_on_cpu ok same cpu:moving_lane gpu:moving_lane_fast)
path_judge(path_gpu_moving_lane_break_104_is_caught WRONG same cpu:moving_lane gpu:moving_lane_break_104)

# Whenever something moves, the sum starts again; 107: it goes on.
set(moving_sum ${moving_scene} --size 320x180 --frames 12 --set renderer=1 --set samples=16 --set samples_per_frame=4)
vkplay_run_test(moving_gpu_sum CODE 0 ARGS ${moving_sum} --set time=1.3 --screenshot ${TEST_OUT}/moving_gpu_sum.png)
foreach(mistake 0 107)
    vkplay_run_test(moving_gpu_sum_${mistake} CODE 0 ARGS ${moving_sum} --set time=0.4 --set time=1.3@3 --set break=${mistake}
        --screenshot ${TEST_OUT}/moving_gpu_sum_${mistake}.png)
    moving_same(moving_gpu_sum_${mistake} moving_gpu_sum ${mistake})
endforeach()

# ---- Real-time paths and their denoiser -------------------------------------------
# book-begin: frames
# How many frames are in each pixel's mean (view 15), four times as fast as
# usual: whoever forgets that things move starts again there, or takes the past
# from somewhere else. Two runs with other random numbers differ by 0.6 on the
# CPU, the mistakes by 5.5 (106, the least) to 27 (108). The rasterizer's
# outlines are not quite those of the rays on the CPU, hence the larger limit:
# 0.5 on the GPU, 2.9 with 106.
# Without early roulette: more noise also makes the denoiser start again more
# often, 1.2 instead of 0.6, and this is about movement.
set(moving_frames ${moving_pose} --size 160x96 --frames 24 --set animate=4 --set view=15 --set sun_size=0.53 --set fast_roulette=0)
set(moving_limit_cpu 1)
set(moving_limit_gpu 1.5)
add_test(NAME moving_cpu_frames COMMAND realtime_on_cpu ${moving_model} ${moving_frames} --out ${TEST_OUT}/moving_cpu_frames.pfm)
set_tests_properties(moving_cpu_frames PROPERTIES FIXTURES_SETUP moving_cpu_frames)
foreach(mistake 0 101 102 106 108)
    foreach(device cpu gpu)
        set(name moving_${device}_frames_${mistake})
        if(device STREQUAL "cpu")
            add_test(NAME ${name} COMMAND realtime_on_cpu ${moving_model} ${moving_frames} --set seed=5 --set break=${mistake}
                --out ${TEST_OUT}/${name}.pfm)
        else()
            vkplay_run_test(${name} CODE 0 ARGS --model ${moving_model} --validate --camera ${moving_frames}
                --set renderer=2 --set seed=5 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.pfm)
        endif()
        add_test(NAME ${name}_content COMMAND compare_light ${TEST_OUT}/${name}.pfm ${TEST_OUT}/moving_cpu_frames.pfm
            --at-most ${moving_limit_${device}})
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};moving_cpu_frames")
        if(mistake)
            set_tests_properties(${name}_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
        endif()
    endforeach()
endforeach()
# book-end: frames

# The same, looking closely past a slat that stands still at the blue box behind
# it, which grows towards the camera. The slat's material may have holes, and such
# parts were once drawn last (170): then `moved` has the box's movement where the
# slat is. The denoiser believes that the slat came nearer, and refuses its past.
# It asks for movement across the surface only, and forgives 1 % of the distance:
# with the slider behind the slat, which moves along it, 170 changed nothing.
# On the CPU, where the order is imitated: 28 of 255 off with 170, 0.0 without.
set(moving_slat 0.68,0.48,-1.35,-24.6,13 --size 160x96 --frames 17 --set animate=4 --set view=15 --set sun_size=0.53 --set fast_roulette=0)
add_test(NAME moving_cpu_slat COMMAND realtime_on_cpu ${moving_model} ${moving_slat} --out ${TEST_OUT}/moving_cpu_slat.pfm)
set_tests_properties(moving_cpu_slat PROPERTIES FIXTURES_SETUP moving_cpu_slat)
foreach(mistake 0 170)
    foreach(device cpu gpu)
        set(name moving_${device}_slat_${mistake})
        if(device STREQUAL "cpu")
            add_test(NAME ${name} COMMAND realtime_on_cpu ${moving_model} ${moving_slat} --set seed=5 --set break=${mistake} --out ${TEST_OUT}/${name}.pfm)
        else()
            vkplay_run_test(${name} CODE 0 ARGS --model ${moving_model} --validate --camera ${moving_slat} --set renderer=2 --set seed=5
                --set break=${mistake} --screenshot ${TEST_OUT}/${name}.pfm)
        endif()
        add_test(NAME ${name}_content COMMAND compare_light ${TEST_OUT}/${name}.pfm ${TEST_OUT}/moving_cpu_slat.pfm --at-most ${moving_limit_${device}})
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};moving_cpu_slat")
        if(mistake)
            set_tests_properties(${name}_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
        endif()
    endforeach()
endforeach()

# The light itself, noise included: closer to the CPU's than with other random
# numbers. Before the material (view 12): the rasterizer reads textures
# filtered, the rays on the CPU do not, and that would be all one sees.
set(moving_light ${moving_pose} --size 160x96 --frames 12 --set animate=4 --set view=12 --set sun_size=0.53)
add_test(NAME moving_cpu_light COMMAND realtime_on_cpu ${moving_model} ${moving_light} --out ${TEST_OUT}/moving_cpu_light.pfm)
add_test(NAME moving_cpu_light_other COMMAND realtime_on_cpu ${moving_model} ${moving_light} --set seed=5
    --out ${TEST_OUT}/moving_cpu_light_other.pfm)
vkplay_run_test(moving_gpu_light CODE 0 ARGS --model ${moving_model} --validate --camera ${moving_light} --set renderer=2
    --screenshot ${TEST_OUT}/moving_gpu_light.pfm)
add_test(NAME moving_gpu_light_as_on_cpu COMMAND compare_light ${TEST_OUT}/moving_gpu_light.pfm ${TEST_OUT}/moving_cpu_light.pfm
    --better-than ${TEST_OUT}/moving_cpu_light_other.pfm 0.8 --mean-within 0.02)
set_tests_properties(moving_cpu_light moving_cpu_light_other moving_gpu_light PROPERTIES FIXTURES_SETUP moving_light)
set_tests_properties(moving_gpu_light_as_on_cpu PROPERTIES FIXTURES_REQUIRED moving_light)

# Two lamps again, one of which has moved: chosen on purpose or found by
# chance, the mean of many frames without a filter has the same light. 109: the
# list has the lamp where it no longer is. few_rays: with all switches that save
# rays. (One that is gone ended paths at the last surface, which asked the list
# instead: with a lamp that moves, 3.9 % of the light were missing.)
set(moving_lamps_light 0,1.1,1,0,-10 --size 96x56 --set time=1.3 --set sky=0 --set sun_strength=0 --set rt_sum=1 --set rt_bounces=2)
set(moving_lamps_model ${CMAKE_SOURCE_DIR}/assets/models/moving_lamps.gltf)
foreach(case chance:0:0 chosen:1:0 109:1:109 few_rays:1:0)
    string(REPLACE ":" ";" case ${case})
    list(POP_FRONT case name lights mistake)
    foreach(device cpu gpu)
        set(test moving_${device}_lamps_${name})
        set(settings ${moving_lamps_light} --set lights=${lights} --set break=${mistake} --set seed=${lights})
        if(name STREQUAL "few_rays")
            list(APPEND settings ${realtime_fast_few_rays})
        endif()
        if(device STREQUAL "cpu")
            add_test(NAME ${test} COMMAND realtime_on_cpu ${moving_lamps_model} ${settings} --frames 512 --out ${TEST_OUT}/${test}.pfm)
        else()
            vkplay_run_test(${test} CODE 0 ARGS --model ${moving_lamps_model} --validate --camera ${settings} --set renderer=2
                --set samples=512 --screenshot ${TEST_OUT}/${test}.pfm)
        endif()
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} TIMEOUT 120)
        if(device STREQUAL "cpu")
            set_tests_properties(${test} PROPERTIES TIMEOUT 900)    # other programs may keep the processor busy
        endif()
        if(NOT name STREQUAL "chance")
            add_test(NAME ${test}_content COMMAND compare_light ${TEST_OUT}/${test}.pfm ${TEST_OUT}/moving_${device}_lamps_chance.pfm --mean-within 0.02)
            set_tests_properties(${test}_content PROPERTIES FIXTURES_REQUIRED "${test};moving_${device}_lamps_chance")
        endif()
        if(mistake)
            set_tests_properties(${test}_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
        endif()
    endforeach()
endforeach()

# Somebody walks past the puddle in the night lane, and is seen in it: a figure
# bent by joints, its way found by the ray that goes into the mirror. The last
# picture of a film at real speed is held against the same moment held still. What
# the filter has made of the mirrored light (view 13): in the finished picture the
# noise of the step that softens mirrors would hide it. 172: the denoiser takes the
# figure for something that stands, and light from before stays on it (mean 4.7 %
# off instead of 0.9, error 29.0 instead of 25.6; 2026-12-23).
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(moving_puddle ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_walker.gltf 0.05,0.34,3.35,11,-14 --size 96x64 --fov 9 --frames 24
        --environment ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_sky.hdr --set sun_strength=0 --set view=13)
    foreach(case still:0:time=4.5:1 0:0:from=4.116667:2 172:172:from=4.116667:2)
        string(REPLACE ":" ";" case ${case})
        list(POP_FRONT case name mistake moment seed)
        add_test(NAME moving_cpu_puddle_${name} COMMAND realtime_on_cpu ${moving_puddle} --set break=${mistake} --set ${moment} --set seed=${seed}
            --out ${TEST_OUT}/moving_cpu_puddle_${name}.pfm)
        set_tests_properties(moving_cpu_puddle_${name} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP moving_cpu_puddle)
    endforeach()
    add_test(NAME moving_cpu_puddle_is_followed COMMAND compare_light ${TEST_OUT}/moving_cpu_puddle_0.pfm ${TEST_OUT}/moving_cpu_puddle_still.pfm
        --exposure 2.5 --better-than ${TEST_OUT}/moving_cpu_puddle_172.pfm 0.92 --mean-within 0.025)
    add_test(NAME moving_cpu_puddle_172_is_caught COMMAND compare_light ${TEST_OUT}/moving_cpu_puddle_172.pfm ${TEST_OUT}/moving_cpu_puddle_still.pfm
        --exposure 2.5 --mean-within 0.025)
    set_tests_properties(moving_cpu_puddle_172_is_caught PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
    set_tests_properties(moving_cpu_puddle_is_followed moving_cpu_puddle_172_is_caught PROPERTIES FIXTURES_REQUIRED moving_cpu_puddle)
endif()

# ---- Trails ---------------------------------------------------------------------------
add_executable(check_trails check_trails.cpp)
target_link_libraries(check_trails PRIVATE vkplay_base)
add_test(NAME trails_checker COMMAND check_trails --self-test)

# trails(<name> <place> <size> <per cent> <per cent in a tile> <settings> [SPEED <n>] [FROM <seconds>] [LATE <frames>]
#        [MASK <picture>] [MISTAKES <n>...])
# How much of what was seen 15 frames ago still shines through where something
# has moved since, and how many frames is the light late? trails.cmake compares
# films with the same moment held still. <settings> are separated by spaces.
set(trails_room_place -DMODEL=${moving_model} -DPOSE=${moving_pose})
set(trails_room_light "sun_size=0.53")
set(trails_lamps_place -DMODEL=${moving_lamps_model} -DPOSE=0,1.1,1,0,-10)
set(trails_lamps_light "sky=0 sun_strength=0 exposure=1")
set(lane ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
set(trails_lane_place -DMODEL=${lane}/night_alley_moving.gltf -DPOSE=0.2,3.0,-5.2,8,48 "-DOPTIONS=--environment ${lane}/night_sky.hdr")
set(trails_lane_light "sun_strength=0 exposure=1.3")
set(trails_puddle_place -DMODEL=${lane}/night_alley_walker.gltf -DPOSE=0.05,0.34,3.35,9.7,-34 "-DOPTIONS=--environment ${lane}/night_sky.hdr")
set(trails_puddle_light ${trails_lane_light})
function(trails name place size all tile settings)
    cmake_parse_arguments(T "" "SPEED;FROM;LATE;MASK;SETS" "MISTAKES" ${ARGN})
    list(JOIN T_MISTAKES " " mistakes)
    set(program vkplay)
    if(name MATCHES "^cpu_")
        set(program realtime_on_cpu)
    endif()
    add_test(NAME trails_${name} COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:${program}> -DCHECK=$<TARGET_FILE:check_trails>
        ${trails_${place}_place} -DSIZE=${size} -DALL=${all} -DTILE=${tile} -DSPEED=${T_SPEED} -DFROM=${T_FROM} -DLATE=${T_LATE} -DMASK=${T_MASK} -DSETS=${T_SETS}
        "-DSETTINGS=${trails_${place}_light} ${settings}" "-DMISTAKES=${mistakes}"
        -DOUT=${TEST_OUT}/trails_${name} -P ${CMAKE_CURRENT_SOURCE_DIR}/trails.cmake)
    set_tests_properties(trails_${name} PROPERTIES RUN_SERIAL ON TIMEOUT 900)
endfunction()
# Our denoiser. The tile is the edge of a sun shadow, whose past knows nothing
# of what casts it: 8 to 9 % there, 0.2 to 0.6 % altogether.
trails(cpu_room room 256x144 1.5 12 "")
# A lamp that glides along, at its own speed. Its light is 11 frames late, and
# 19 without the gentle pull (106, see anti-lag in denoise.slang). The other two
# numbers are about the lamp itself.
trails(cpu_lamps lamps 192x112 15 25 "" SPEED 1 LATE 14 MISTAKES 106)
# The upscalers mix finished pictures, so there a trail would be seen first.
# 105: ours does not know that things move. 101: nobody is told of movement.
# On the RTX 2000 Ada (2026-12-22), right and with the mistake: ours 1.22 and
# 4.05 %, DLSS 2.99 and 3.89 %, Ray Reconstruction 1.65 and 2.82 %. The worst
# tiles, 38 to 47 %, are the front edges of sun shadows on the ground, which are
# two frames late.
trails(gpu_room_ours room 640x360 2 55 "renderer=2 upscaler=1" MISTAKES 105)
# Below the umbrellas 1.5 to 4.5 %, in the worst tile 15 to 20 %. Look at
# map_film_0_.png: there must be no outline of an umbrella in its lowest part.
trails(gpu_lane_ours lane 640x360 6.5 35 "renderer=2 upscaler=1")
# Gliding light in the renderer. No GPU has run this yet.
# The worst tile is the metal ball: mirrors do not know how the things seen in
# them move, so a lamp's mirror image is late (a known gap). On the walls the
# light is 16 frames late with our denoiser, 22 with mistake 106, and 6 with Ray
# Reconstruction.
trails(gpu_lamps_ours lamps 640x360 15 85 "renderer=2 upscaler=1" SPEED 1 LATE 18 MISTAKES 106)
if(VKPLAY_DLSS)
    trails(gpu_room_dlss room 640x360 3.4 55 "renderer=2 upscaler=2 quality=1" MISTAKES 101)
    trails(gpu_lane_dlss lane 640x360 6.5 35 "renderer=2 upscaler=2 quality=1")
    if(VKPLAY_DLSS_RR)
        trails(gpu_room_reconstruction room 640x360 2.2 55 "renderer=2 upscaler=3 quality=1" MISTAKES 101)
        trails(gpu_lane_reconstruction lane 640x360 6.5 35 "renderer=2 upscaler=3 quality=1")
        trails(gpu_lamps_reconstruction lamps 640x360 15 60 "renderer=2 upscaler=3 quality=1" SPEED 1 LATE 14)
        # Somebody walks by and is seen in a puddle; the mask is where. On the RTX 3080 (2026-12-23) 7 % of the old image
        # are left, and 35 % if Ray Reconstruction only knows how far away mirrored things are.
        trails(gpu_puddle_reconstruction puddle 640x360 15 95 "renderer=2 upscaler=3 quality=1" SPEED 1 FROM 4
            MASK ${CMAKE_SOURCE_DIR}/tools/measure/puddle_mask.png MISTAKES 250 251)
    endif()
endif()

# ---- Upscalers ------------------------------------------------------------------------
# As in taa_tests.cmake, with a camera that stands still and things that do
# not. The worst place is the shadow of the sliding box: without light_changed
# in taa_core.slang, as with 105, it lost 9.3 to the picture without
# anti-aliasing (2026-12-22). Motion vectors: moving_gpu_frames_101 and _108.
set(taa_scene --model ${moving_model} --set tonemapper=2)
taa_view(things 40 --camera ${moving_pose})
taa_test(things 1 0 0.8 8)
taa_test(things 1 105 0.8 8)

set(moving_upscaled ${moving_scene} --size 640x360 --frames 16)
if(VKPLAY_DLSS)
    # Do the shadows of moving things lag with DLSS, too? No motion vector tells
    # of them. The answer says where the picture is worst. (They do not, 2026-12-22.)
    # An RTX 3080 filters textures differently (book, "Motion and history"): 0.87 there.
    vkplay_run_test(moving_gpu_dlss_things CODE 0 REGEX "DLSS: [a-zA-Z ]+, [0-9x]+ to 640x360" WITHOUT "${DLSS_IS_OUT}"
        ARGS ${taa_args_things} --size 640x360 --validate --set upscaler=2 --set quality=0 --screenshot ${TEST_OUT}/moving_gpu_dlss_things.png)
    add_test(NAME moving_gpu_dlss_things_content COMMAND check_taa ${TEST_OUT}/moving_gpu_dlss_things.png
        ${TEST_OUT}/taa_things_large.png ${TEST_OUT}/taa_things_plain.png 0.9 8)
    set_tests_properties(moving_gpu_dlss_things PROPERTIES FIXTURES_SETUP moving_gpu_dlss_things RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    set_tests_properties(moving_gpu_dlss_things_content PROPERTIES FIXTURES_REQUIRED "moving_gpu_dlss_things;taa_things" LABELS dlss)
    vkplay_run_test(moving_gpu_dlss CODE 0 ARGS ${moving_upscaled} --set renderer=2 --set upscaler=2 --set quality=3
        --screenshot ${TEST_OUT}/moving_gpu_dlss.png)
    set_tests_properties(moving_gpu_dlss PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    if(VKPLAY_DLSS_RR)
        vkplay_run_test(moving_gpu_reconstruction CODE 0 ARGS ${moving_upscaled} --set renderer=2 --set upscaler=3 --set quality=3
            --screenshot ${TEST_OUT}/moving_gpu_reconstruction.png)
        set_tests_properties(moving_gpu_reconstruction PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    endif()
endif()
# The night lane in the wind: many things, thousands of lamps, large textures.
vkplay_run_test(moving_gpu_lane CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_moving.gltf --validate
    --environment ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_sky.hdr --camera 0.3,1.5,-3.6,8,24 --size 640x360 --frames 16
    --set sun_strength=0 --set exposure=1.3 --set renderer=2 --set upscaler=1 --set scale=0.5 --screenshot ${TEST_OUT}/moving_gpu_lane.png)
set_tests_properties(moving_gpu_lane PROPERTIES RUN_SERIAL ON TIMEOUT 300)
# Everything at once that can be timed, down to the last pass.
vkplay_run_test(moving_gpu_lane_times CODE 0 REGEX "tonemap +median" WITHOUT "not timed" ARGS
    --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_moving.gltf --validate
    --environment ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_sky.hdr --camera 0.3,1.5,-3.6,8,24 --size 320x180 --frames 5 --ui
    --set exposure=1.3 --set renderer=2 --set upscaler=1 --set denoise_passes=6 --set sun_size=0.5 --set fog=0.02 --set steam=1 --set bloom=0.05
    --set auto_exposure=1 --benchmark ${TEST_OUT}/moving_gpu_lane_times.json)
set_tests_properties(moving_gpu_lane_times PROPERTIES RUN_SERIAL ON TIMEOUT 300)
vkplay_run_test(moving_gpu_selftest CODE 0 ARGS --scene model --model ${moving_model} --validate --selftest --set renderer=2
    --set upscaler=1 --set scale=0.6)
set_tests_properties(moving_gpu_selftest PROPERTIES RUN_SERIAL ON)

# Never before the plan of the structures and the list of moving things have
# been found right without a GPU.
get_property(tests DIRECTORY PROPERTY TESTS)
foreach(test ${tests})
    if(test MATCHES "^(moving_gpu_|trails_gpu_|path_gpu_moving|taa_things_|taa_break_[0-9]+_things)" AND NOT test MATCHES "(_content|_same_picture|_as_on_cpu|_as_reference|_is_caught)$")
        set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED accel_plan)
    endif()
endforeach()
