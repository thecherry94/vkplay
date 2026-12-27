# Path-traced light in real time (--set renderer=2), judged against the
# committed references and against many samples of the same view. Included
# from CMakeLists.txt after reference_tests.cmake, whose scenes it uses.
#
#   realtime_cpu_*    the same shaders on the CPU (cpu/realtime_on_cpu.cpp)
#   realtime_gpu_*    the renderer
# From harmless to demanding: realtime_gpu_small, _signals_*, _view_*, _cut_*, _taa,
# _dlss, _reconstruction, _selftest, _converges_*, _frozen_*, _showcase_*.
add_executable(compare_light compare_light.cpp)
target_link_libraries(compare_light PRIVATE vkplay_base)

# The clock stands: the waves of its pool move, and then the reference would start again in every frame.
set(REALTIME_COURT --model ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf --set time=2)
set(REALTIME_SUN --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53)

# ---- The mean of many frames is the reference -----------------------------
# book-begin: converges
# Light that is only noisy, not wrong, must have the right mean. No filter,
# one path per frame, a new place in the pixel each time. The CPU version stores
# surfaces exactly. The renderer rounds colours and roughness to 8 bits, which
# changes the light of a tile of `floor` by 1.25 %.
set(realtime_light_sun+sky "")
set(realtime_light_sky --set sun_strength=0)
set(realtime_light_dark --set sun_strength=0 --environment ${REFERENCE_MODELS}/black.hdr)
set(realtime_light_white --set sun_strength=0 --environment ${REFERENCE_MODELS}/white.hdr)

# realtime_converges(<scene> [number of a deliberate mistake | by_chance | <fast> [number]])
# by_chance: lamps are not chosen on purpose. <fast>: with the settings in
# realtime_fast_<fast>.
set(realtime_fast_few_rays --set fast_later_ray=1 --set fast_visible_ray=1 --set fast_roulette=1 --set light_regions=1
    --set rt_light_candidates=2 --set fast_one_lamp=1)
set(realtime_fast_seldom ${realtime_fast_few_rays} --set rt_seldom_lamps=1e6)       # nearly everywhere one point in sixteen asks for a lamp
set(realtime_fast_open ${realtime_fast_few_rays} --set rt_lamps_by_chance=2)         # everything lies under the open sky: the second shader draws it all
function(realtime_converges name)
    reference_scene(scene ${name})
    set(bounces 16)
    if("--bounces" IN_LIST scene_options)
        list(FIND scene_options "--bounces" at)
        math(EXPR at "${at} + 1")
        list(GET scene_options ${at} bounces)
    endif()
    set(settings --size ${REFERENCE_SIZE} --set rt_sum=1 --set rt_bounces=${bounces} --set rt_metal_bounces=0 ${realtime_light_${scene_light}})
    set(end is_right)
    set(suffix ${name})
    if(ARGN STREQUAL "by_chance")
        list(APPEND settings --set lights=0)
        set(suffix ${name}_by_chance)
    elseif(DEFINED realtime_fast_${ARGV1})
        list(APPEND settings ${realtime_fast_${ARGV1}})
        set(suffix ${name}_${ARGV1})
        if(ARGC GREATER 2)
            list(APPEND settings --set break=${ARGV2})
            set(end is_caught)
            set(suffix break_${ARGV2})
        endif()
    elseif(ARGN)
        list(APPEND settings --set break=${ARGN})
        set(end is_caught)
        set(suffix break_${ARGN})
    endif()
    set(model ${REFERENCE_MODELS}/${scene_file}.gltf)
    set(cpu ${TEST_OUT}/realtime_cpu_${suffix}.pfm)
    set(gpu ${TEST_OUT}/realtime_gpu_${suffix}.pfm)
    set(frames 512)
    if(name MATCHES "^squares2?$")
        set(frames 1024)            # a dark room; just enough to find what must be found
    elseif(suffix MATCHES "seldom|open")
        set(frames 1536)            # most points find no lamp, the others sixteen; or whoever meets one
    endif()
    add_test(NAME realtime_cpu_${suffix} COMMAND realtime_on_cpu ${model} ${scene_pose} ${settings} --exact 1 --frames ${frames} --out ${cpu})
    set_tests_properties(realtime_cpu_${suffix} PROPERTIES PROCESSORS 8 TIMEOUT 900)
    set(samples 2048)
    if(suffix MATCHES "few_rays|seldom|open")
        set(samples 6144)           # noisier
    endif()
    vkplay_run_test(realtime_gpu_converges_${suffix} CODE 0 ARGS --model ${model} --camera ${scene_pose} --validate
        --set renderer=2 ${settings} --set samples=${samples} --screenshot ${gpu})
    set_tests_properties(realtime_gpu_converges_${suffix} PROPERTIES RUN_SERIAL ON TIMEOUT 120)
    foreach(test realtime_cpu_${suffix} realtime_gpu_converges_${suffix})
        set(file ${cpu})
        set(allowance 0.004)
        set(must_find 0.006)    # what is allowed, and 0.2 % for the noise
        set(regions "")
        if(test MATCHES "gpu")
            set(file ${gpu})
            if(name MATCHES "^(floor|mirror|sheet|metals|rough|bumps|leaves|leaves_night|leaves_behind|bare)$")
                set(allowance 0.015)    # colours and roughness between two 8-bit steps
                set(must_find 0.017)
            endif()
            if(name MATCHES "^(relief|bumps)$")
                # Small pictures: a pixel covers three texels of the bumps. The rasterizer
                # reads a coarser mip level there, the reference never does. Imitated on
                # the CPU, one region gets 1.4 % brighter, the picture 0.2 %.
                set(regions --region-allowance 0.02)
            endif()
        endif()
        if((name MATCHES "^(panel|lamps|lamps1|lamps_day|lamps_day2)$" OR suffix MATCHES "few_rays") AND must_find LESS 0.009)
            set(must_find 0.009)        # small lamps; or fewer rays
        endif()
        if(test MATCHES "gpu" AND name MATCHES "^lamps1?$")
            # The edge of a bright lamp is in the picture. Here a pixel is looked at in its
            # centre only, in the reference everywhere, and more samples do not help. On an
            # RTX 3080 a column of centres lies on the lamp: 1.32 to 1.40 % can be found.
            set(must_find 0.015)
        endif()
        if(name STREQUAL "leaves_night")
            # Its lamp is small, and the leaf before it takes most of the light. On the card the allowance for 8-bit colours comes on top.
            set(must_find 0.012)
            if(test MATCHES "gpu")
                set(must_find 0.025)
            endif()
        endif()
        if(name STREQUAL "bodies")
            set(must_find 0.01)         # 0.64 % can be found
        endif()
        if(suffix MATCHES "by_chance$")
            set(must_find 0.015)        # they are noisier still
        endif()
        add_test(NAME ${test}_${end} COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${name} --allowance ${allowance} ${regions} --must-find ${must_find})
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test})
        set_tests_properties(${test}_${end} PROPERTIES FIXTURES_REQUIRED ${test})
        if(end STREQUAL "is_caught")
            set_tests_properties(${test}_${end} PROPERTIES PASS_REGULAR_EXPRESSION "pictures DIFFER")
        endif()
    endforeach()
endfunction()
# (Glass and water are simplified in real time, see glass_tests.cmake and clear_tests.cmake.)
set(realtime_exact ${REFERENCE_SCENES})
list(REMOVE_ITEM realtime_exact panes panes_metal glass glass_night bottles bottles_night clear)
foreach(name ${realtime_exact})
    realtime_converges(${name})
endforeach()
# Material colour forgotten, the sun counted twice, the sky counted twice.
realtime_converges(corner 60)
realtime_converges(floor 62)
realtime_converges(sheet 63)
# Leaves let no light through, or without their tint; what is bare has a skin; the sun does not count behind a leaf.
foreach(mistake 536 537 538)
    realtime_converges(leaves ${mistake})
endforeach()
realtime_converges(leaves_behind 539)     # nobody sees it from the other side
realtime_converges(bare 630)              # what is bare mirrors, in the shader for scenes without leaves
# Round things from few triangles: nothing is lifted, everything is however high the sun stands, edges shaded round as well, and normals that are not
# turned with their object. (783, what bends two ways is not lifted, changes one region by 1.5 % and hides in the noise. roundness_on_cpu finds it, and 785.)
foreach(mistake 780 781 782 784)
    realtime_converges(round ${mistake})
endforeach()
# Lamps, found by chance as the paths did before they had a list of them; and
# the mistakes of lights.slang.
realtime_converges(bodies 976)            # a glow around the image of a lamp's body
realtime_converges(lamps by_chance)
realtime_converges(squares by_chance)
foreach(mistake 80 81 82 83)
    realtime_converges(lamps ${mistake})
endforeach()
# Fewer rays for the same light (fast_paths.h): the same mean. lamps_day has
# sun, sky and lamps to choose from, in lamps_day2 the surface behind the
# visible one is the last. 140: the one that is kept is not weighted for the
# others; 141: what a region of the scene prefers is not taken into account;
# 142: paths that live on do not carry the light of those that chance has ended;
# 280: a lamp taken unweighed is not divided by its chance.
foreach(name corner corner2 metals panel lamps squares2 lamps_day lamps_day2 leaves)
    realtime_converges(${name} few_rays)
endforeach()
# Where lamps are nothing beside daylight few ask for one: on average that must not change anything. 851: what they find does not count for the others.
realtime_converges(lamps_day seldom)
realtime_converges(lamps_day2 seldom)
realtime_converges(lamps_day seldom 851)
# The shader for what lies under the open sky finds lamps by chance. 853: neither of the two takes a pixel.
realtime_converges(lamps_day open)
realtime_converges(leaves open)
realtime_converges(lamps_day open 853)
realtime_converges(lamps_day2 few_rays 140)
realtime_converges(lamps few_rays 141)
realtime_converges(corner few_rays 142)
realtime_converges(lamps few_rays 280)
# book-end: converges

# book-begin: one-lamp
# A later surface that looks at one lamp takes it unweighed (one_light in
# lights.slang). That is the same picture, noise included; only the last digits
# are rounded in another way. 281: it draws one random number less, and gets
# a picture just as right, but another one. With two lamps to look at there is something to
# choose, and the switch must do nothing at all.
reference_scene(scene lamps)
foreach(device cpu gpu)
    foreach(case weighed:0:1:0 taken:1:1:0 break_281:1:1:281 two:0:2:0 two_switched:1:2:0)
        string(REPLACE ":" ";" case ${case})
        list(GET case 0 name)
        list(GET case 1 on)
        list(GET case 2 lamps)
        list(GET case 3 mistake)
        set(test realtime_${device}_one_lamp_${name})
        set(arguments --size 160x96 --frames 4 --set rt_sum=1 --set sun_strength=0 --set fast_one_lamp=${on} --set rt_later_candidates=${lamps} --set break=${mistake})
        if(device STREQUAL cpu)
            add_test(NAME ${test} COMMAND realtime_on_cpu ${REFERENCE_MODELS}/${scene_file}.gltf ${scene_pose} ${arguments} --out ${TEST_OUT}/${test}.pfm)
        else()
            vkplay_run_test(${test} CODE 0 ARGS --model ${REFERENCE_MODELS}/${scene_file}.gltf --validate --set renderer=2 --camera ${scene_pose}
                ${arguments} --set samples=4 --screenshot ${TEST_OUT}/${test}.pfm)
        endif()
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP realtime_${device}_one_lamp)
    endforeach()
    set(file ${TEST_OUT}/realtime_${device}_one_lamp)
    add_test(NAME realtime_${device}_one_lamp_is_the_same COMMAND compare_light ${file}_taken.pfm ${file}_weighed.pfm --at-most 0.05)
    add_test(NAME realtime_${device}_one_lamp_281_is_caught COMMAND compare_light ${file}_break_281.pfm ${file}_weighed.pfm --at-most 0.05)
    set_tests_properties(realtime_${device}_one_lamp_281_is_caught PROPERTIES WILL_FAIL ON)
    add_test(NAME realtime_${device}_one_lamp_two_are_weighed COMMAND ${CMAKE_COMMAND} -E compare_files ${file}_two.pfm ${file}_two_switched.pfm)
    set_tests_properties(realtime_${device}_one_lamp_is_the_same realtime_${device}_one_lamp_281_is_caught realtime_${device}_one_lamp_two_are_weighed
        PROPERTIES FIXTURES_REQUIRED realtime_${device}_one_lamp)
endforeach()
# book-end: one-lamp

# The same noise in every frame (61) does not change what the mean of the
# whole picture is, only that it never becomes calm.
set(settings --size ${REFERENCE_SIZE} --set rt_sum=1 --set rt_bounces=16 ${realtime_light_sky} --set seed=3)
reference_scene(scene metals)
foreach(mistake 0 61)
    foreach(where cpu gpu)
        set(name realtime_${where}_frozen_${mistake})
        set(file ${TEST_OUT}/${name}.pfm)
        if(where STREQUAL "cpu")
            add_test(NAME ${name} COMMAND realtime_on_cpu ${REFERENCE_MODELS}/metals.gltf ${scene_pose} ${settings}
                --set break=${mistake} --exact 1 --frames 512 --out ${file})
            set_tests_properties(${name} PROPERTIES PROCESSORS 8 TIMEOUT 900)
            set(right realtime_cpu_metals)
        else()
            vkplay_run_test(${name} CODE 0 ARGS --model ${REFERENCE_MODELS}/metals.gltf --camera ${scene_pose} --validate --set renderer=2
                ${settings} --set break=${mistake} --set samples=512 --screenshot ${file})
            set_tests_properties(${name} PROPERTIES RUN_SERIAL ON TIMEOUT 120)
            set(right realtime_gpu_metals)
        endif()
        add_test(NAME ${name}_content COMMAND compare_light ${file} ${TEST_OUT}/${right}.pfm --at-most 6)
        string(REPLACE realtime_gpu_ realtime_gpu_converges_ fixture ${right})
        set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
        set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED "${name};${fixture}")
        if(mistake EQUAL 61)
            set_tests_properties(${name}_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
        endif()
    endforeach()
endforeach()

# ---- Between walls of metal --------------------------------------------------
# The copper basin under the pigment table, seen from above. Its light has touched many surfaces.
# With three per path (0) 20 % of it are missing, above all the red, and it looks black inside.
set(basin_pose 3.95,0.66,1.9,-90,-42)
add_test(NAME realtime_cpu_basin_truth COMMAND path_on_cpu ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf ${basin_pose}
    ${TEST_OUT}/realtime_cpu_basin_truth.pfm ${REALTIME_SUN} --size 32x18 --set bounces=16 --set samples=256)
vkplay_run_test(realtime_gpu_basin_truth CODE 0 ARGS ${REALTIME_COURT} --camera ${basin_pose} ${REALTIME_SUN} --size 64x36 --set renderer=1
    --set bounces=16 --set samples=1024 --screenshot ${TEST_OUT}/realtime_gpu_basin_truth.pfm)
foreach(more 0 5)
    add_test(NAME realtime_cpu_basin_${more} COMMAND realtime_on_cpu ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf ${basin_pose}
        ${REALTIME_SUN} --size 32x18 --exact 1 --set rt_sum=1 --set rt_metal_bounces=${more} --frames 256 --out ${TEST_OUT}/realtime_cpu_basin_${more}.pfm)
    vkplay_run_test(realtime_gpu_basin_${more} CODE 0 ARGS ${REALTIME_COURT} --camera ${basin_pose} ${REALTIME_SUN} --size 64x36 --validate --set renderer=2
        --set rt_sum=1 --set rt_metal_bounces=${more} --set samples=1024 --screenshot ${TEST_OUT}/realtime_gpu_basin_${more}.pfm)
endforeach()
foreach(where cpu gpu)
    set(made realtime_${where}_basin_truth realtime_${where}_basin_0 realtime_${where}_basin_5)
    set_tests_properties(${made} PROPERTIES FIXTURES_SETUP realtime_${where}_basin TIMEOUT 300)
    foreach(more 0 5)
        set(name realtime_${where}_basin_${more}_content)
        add_test(NAME ${name} COMMAND compare_light ${TEST_OUT}/realtime_${where}_basin_${more}.pfm ${TEST_OUT}/realtime_${where}_basin_truth.pfm --mean-within 0.15)
        set_tests_properties(${name} PROPERTIES FIXTURES_REQUIRED realtime_${where}_basin)
    endforeach()
    set_tests_properties(realtime_${where}_basin_0_content PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
endforeach()
set_tests_properties(realtime_cpu_basin_truth realtime_cpu_basin_0 realtime_cpu_basin_5 PROPERTIES PROCESSORS 8 TIMEOUT 900)

# ---- The filtered picture --------------------------------------------------
# On the CPU at a sixth of the real width and height, but as fine as there
# (--fov). A limit is about a tenth above what was measured on 2026-12-22;
# a part of each is the noise that 256 paths per pixel leave in the truth.
# realtime_cpu_view(<name> <pose> <most error> [arguments...])
function(realtime_cpu_view name pose error)
    add_test(NAME realtime_cpu_${name} COMMAND realtime_on_cpu ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf ${pose}
        --fov 11 ${REALTIME_SUN} --set exposure=1.5 --truth 256 --at-most ${error} --mean-within 0.04 ${ARGN})
    set_tests_properties(realtime_cpu_${name} PROPERTIES PROCESSORS 8 TIMEOUT 900)
endfunction()
# Half a minute each, but two minutes in a debug build: there the small world
# of denoiser_on_cpu has to do.
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    realtime_cpu_view(first 4.2,1.65,3.75,50,-3 30 --frames 1)
    realtime_cpu_view(still 4.2,1.65,3.75,50,-3 20.5 --frames 32)
    # Walking sideways to the same place, 2 cm per frame; through the lens of
    # --fov that is three pixels per frame.
    realtime_cpu_view(moving 3.8,1.65,3.75,50,-3 22.5 --frames 21 --path move:0.02,0,0)
    realtime_cpu_view(jittered 3.8,1.65,3.75,50,-3 24.5 --frames 21 --path move:0.02,0,0 --set jitter=1)
    # The pool, walking past it: 11.5, but 21.1 with the light filtered on the
    # water instead of on what is seen in it and through it (rt_mirrors=0).
    realtime_cpu_view(pool 0.0,0.75,3.3,0,-24 13 --fov 14 --size 128x72 --frames 14 --path move:0.02,0,0 --set jitter=1)
endif()

# How much water returns. Everywhere else the share that a material returns is
# divided out and multiplied again, so nobody notices when it is wrong. In a
# mirror that one looks through it is multiplied only. Seen flat, where water
# mirrors most; the ground fills the picture. Truth: without looking through.
add_test(NAME realtime_cpu_water_returns COMMAND realtime_on_cpu ${REFERENCE_MODELS}/water.gltf 0,0.3,0.6,0,-10 --fov 16 --size 96x48
    ${realtime_light_white} --set denoise=0 --paths 64 --truth 1024 --at-most 1.4 --mean-within 0.004)
set_tests_properties(realtime_cpu_water_returns PROPERTIES PROCESSORS 8 TIMEOUT 900)
# Puddles in wet ground, walking past. What the denoiser remembers of a mirror's
# light is that of what stands in it, and must not get into the ground beside
# it (71: it does, and 2.7 % of the light are gone).
foreach(mistake 0 71)
    add_test(NAME realtime_cpu_puddles_${mistake} COMMAND realtime_on_cpu ${REFERENCE_MODELS}/puddles.gltf 0,0.4,0.5,0,-14 --fov 20 --size 96x54
        ${realtime_light_white} --set break=${mistake} --frames 16 --path move:0.006,0,0 --truth 1024 --at-most 2 --mean-within 0.004)
    set_tests_properties(realtime_cpu_puddles_${mistake} PROPERTIES PROCESSORS 8 TIMEOUT 900)
endforeach()
set_tests_properties(realtime_cpu_puddles_71 PROPERTIES PASS_REGULAR_EXPRESSION "picture WRONG")

# Lamps in a puddle, softened by looks aside. Two questions, because each can be
# had at the cost of the other: is the picture calm, and is it as soft as the
# water is rough? Measured on 2026-12-23: swim 1.29, and 2.18 if a look reads
# one pixel only (177). The mean of 48 pictures is 2.6 from what 64 such
# looks give, and 3.4 if the looks reach back over the middle (178).
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(night_lane ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
    foreach(case looks:177:64 0:0:16 177:177:16 178:178:16)
        string(REPLACE ":" ";" case ${case})
        list(POP_FRONT case name mistake looks)
        add_test(NAME realtime_cpu_glow_${name} COMMAND realtime_on_cpu ${night_lane}/night_alley_walker.gltf 0.05,0.34,3.35,9.7,-15
            --size 96x64 --fov 9 --frames 28 --noise 24 --environment ${night_lane}/night_sky.hdr --set sun_strength=0 --set exposure=1.3 --set time=2
            --set break=${mistake} --set rt_mirror_blur=${looks} --mean ${TEST_OUT}/realtime_cpu_glow_${name}.pfm --swim-at-most 1.65)
        set_tests_properties(realtime_cpu_glow_${name} PROPERTIES PROCESSORS 8 TIMEOUT 900 FIXTURES_SETUP realtime_cpu_glow)
    endforeach()
    set_tests_properties(realtime_cpu_glow_177 PROPERTIES PASS_REGULAR_EXPRESSION "picture RESTLESS")
    foreach(mistake 0 178)
        add_test(NAME realtime_cpu_glow_${mistake}_is_soft COMMAND compare_light ${TEST_OUT}/realtime_cpu_glow_${mistake}.pfm
            ${TEST_OUT}/realtime_cpu_glow_looks.pfm --exposure 1.3 --at-most 3 --mean-within 0.01)
        set_tests_properties(realtime_cpu_glow_${mistake}_is_soft PROPERTIES FIXTURES_REQUIRED realtime_cpu_glow)
    endforeach()
    set_tests_properties(realtime_cpu_glow_178_is_soft PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")
endif()

# ---- The renderer ------------------------------------------------------------
set(realtime_room --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --validate --set renderer=2)
set(realtime_room_pose 0,1.5,3.5,0,0)

# The first to run: 64x64 pixels, three frames.
vkplay_run_test(realtime_gpu_small CODE 0 ARGS ${realtime_room} --camera ${realtime_room_pose} --size 64x64
    --screenshot ${TEST_OUT}/realtime_gpu_small.png)

# A large picture loses nothing in silence (test_path_plan asks the same without
# a GPU). The heaviest of these tests: 8.3 million pixels, in up to 2 x 68 portions.
vkplay_run_test(realtime_gpu_large CODE 0 WITHOUT "too many for these settings" ARGS ${realtime_room} --camera ${realtime_room_pose}
    --size 3840x2160 --screenshot ${TEST_OUT}/realtime_gpu_large.png)
set_tests_properties(realtime_gpu_large PROPERTIES RUN_SERIAL ON TIMEOUT 120)

# The same picture as on the CPU, noise included, before and after the filter:
# rays, arithmetic, barriers and bindings are right. No textures in this room.
# `mirror` looks at a sheet that cs_mirrors looks through.
reference_scene(scene mirror)
foreach(case one:0:1 filtered:1:12 mirror:1:12)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 denoise)
    list(GET case 2 frames)
    set(arguments --size 160x96 --frames ${frames} --path move:0.02,0,0 --set denoise=${denoise} --set sun_size=0.53)
    set(file ${TEST_OUT}/realtime_signals_${name})
    set(model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf)
    set(pose ${realtime_room_pose})
    if(name STREQUAL mirror)
        set(model ${REFERENCE_MODELS}/${scene_file}.gltf)
        set(pose ${scene_pose})
    endif()
    add_test(NAME realtime_cpu_signals_${name} COMMAND realtime_on_cpu ${model} ${pose} ${arguments} --out ${file}_cpu.pfm)
    add_test(NAME realtime_cpu_signals_other_${name} COMMAND realtime_on_cpu ${model} ${pose} ${arguments} --set seed=5 --out ${file}_other.pfm)
    vkplay_run_test(realtime_gpu_signals_${name} CODE 0 ARGS --model ${model} --validate --set renderer=2 --camera ${pose} ${arguments}
        --screenshot ${file}_gpu.pfm)
    set_tests_properties(realtime_cpu_signals_${name} realtime_cpu_signals_other_${name} realtime_gpu_signals_${name}
        PROPERTIES FIXTURES_SETUP realtime_signals_${name})
    # Much closer than with other random numbers. In the scene with the mirror
    # these change nothing: nobody blocks the sky, and what is mirrored is exact.
    # There it is 0.2 of 255, from colours stored in 8 bits.
    set(limit --better-than ${file}_other.pfm 0.4)
    if(name STREQUAL mirror)
        set(limit --at-most 0.5)
    endif()
    add_test(NAME realtime_gpu_signals_${name}_as_on_cpu COMMAND compare_light ${file}_gpu.pfm ${file}_cpu.pfm
        ${limit} --mean-within 0.01)
    set_tests_properties(realtime_gpu_signals_${name}_as_on_cpu PROPERTIES FIXTURES_REQUIRED realtime_signals_${name})
endforeach()

# In groups of 32 threads the picture is the same as in groups of 64, bit for
# bit. 240: half as large, but not twice as many. Still the scene `mirror`, in
# which both shaders have something to do.
foreach(case 64:0:0 32:1:0 break_240:1:240)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 small)
    list(GET case 2 mistake)
    vkplay_run_test(realtime_gpu_groups_${name} CODE 0 ARGS --model ${REFERENCE_MODELS}/${scene_file}.gltf --validate --set renderer=2
        --camera ${scene_pose} --size 160x93 --frames 2 --set denoise=0 --set fast_groups=${small} --set break=${mistake}
        --screenshot ${TEST_OUT}/realtime_gpu_groups_${name}.pfm)
    set_tests_properties(realtime_gpu_groups_${name} PROPERTIES FIXTURES_SETUP realtime_gpu_groups)
endforeach()
foreach(case 32:agree break_240:is_caught)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 end)
    add_test(NAME realtime_gpu_groups_${name}_${end} COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/realtime_gpu_groups_64.pfm
        ${TEST_OUT}/realtime_gpu_groups_${name}.pfm)
    set_tests_properties(realtime_gpu_groups_${name}_${end} PROPERTIES FIXTURES_REQUIRED realtime_gpu_groups)
endforeach()
set_tests_properties(realtime_gpu_groups_break_240_is_caught PROPERTIES WILL_FAIL ON)

# Every debug view, every upscaler, through every resize: no validation errors.
foreach(view RANGE 9 17)
    vkplay_run_test(realtime_gpu_view_${view} CODE 0 ARGS ${realtime_room} --camera ${realtime_room_pose} --size 320x180
        --set view=${view} --screenshot ${TEST_OUT}/realtime_gpu_view_${view}.png)
endforeach()
vkplay_run_test(realtime_gpu_taa CODE 0 ARGS ${realtime_room} --camera ${realtime_room_pose} --size 640x360 --frames 16
    --set upscaler=1 --set scale=0.5 --screenshot ${TEST_OUT}/realtime_gpu_taa.png)
if(VKPLAY_DLSS)
    # Ray Reconstruction gets the noisy light; our denoiser rests.
    vkplay_run_test(realtime_gpu_reconstruction CODE 0 ARGS ${realtime_room} --camera ${realtime_room_pose} --size 640x360 --frames 16
        --set upscaler=3 --set quality=3 --screenshot ${TEST_OUT}/realtime_gpu_reconstruction.png)
    set_tests_properties(realtime_gpu_reconstruction PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
    vkplay_run_test(realtime_gpu_dlss CODE 0 ARGS ${realtime_room} --camera ${realtime_room_pose} --size 640x360 --frames 16
        --set upscaler=2 --set quality=3 --screenshot ${TEST_OUT}/realtime_gpu_dlss.png)
    set_tests_properties(realtime_gpu_dlss PROPERTIES RUN_SERIAL ON LABELS dlss TIMEOUT 120)
endif()
vkplay_run_test(realtime_gpu_selftest CODE 0 ARGS --scene model --validate --selftest --set renderer=2 --set upscaler=1 --set scale=0.6)
set_tests_properties(realtime_gpu_selftest PROPERTIES RUN_SERIAL ON)

# After a cut the picture is that of a fresh start, bit for bit; not if the
# denoiser is not told (66). The camera only turns, see taa_cut_*.
vkplay_run_test(realtime_gpu_cut_fresh CODE 0 ARGS ${realtime_room} --size 320x180 --camera 0,1.5,3.5,10,0 --frames 5
    --screenshot ${TEST_OUT}/realtime_gpu_cut_fresh.png)
foreach(mistake 0 66)
    set(name realtime_gpu_cut_${mistake})
    vkplay_run_test(${name} CODE 0 ARGS ${realtime_room} --size 320x180 --camera ${realtime_room_pose} --path cut:7,0,1.5,3.5,10,0
        --frames 12 --set break=${mistake} --screenshot ${TEST_OUT}/${name}.png)
    add_test(NAME ${name}_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/${name}.png ${TEST_OUT}/realtime_gpu_cut_fresh.png)
    set_tests_properties(${name} realtime_gpu_cut_fresh PROPERTIES FIXTURES_SETUP realtime_gpu_cut)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED realtime_gpu_cut)
endforeach()
# compare_files says so with its exit code alone; it prints nothing.
set_tests_properties(realtime_gpu_cut_66_content PROPERTIES WILL_FAIL ON)

# The dyer's court against many samples of the last frame's view, both at
# 640x360 and smoothed over pixels: standing still, and after walking there.
# The limits are guesses until the first run; then a tenth above what it says.
set(realtime_view ${REALTIME_COURT} ${REALTIME_SUN} --size 640x360 --validate)
vkplay_run_test(realtime_gpu_showcase_reference CODE 0 ARGS ${realtime_view} --camera 4.2,1.65,3.75,50,-3 --set renderer=1
    --set samples=1024 --set bounces=3 --screenshot ${TEST_OUT}/realtime_gpu_reference.pfm)
set_tests_properties(realtime_gpu_showcase_reference PROPERTIES RUN_SERIAL ON TIMEOUT 180 FIXTURES_SETUP realtime_gpu_reference)
foreach(case "still;4.2,1.65,3.75,50,-3;move:0,0,0;16" "moving;2.94,1.65,3.75,50,-3;move:0.02,0,0;22")
    list(GET case 0 name)
    list(GET case 1 pose)
    list(GET case 2 path)
    list(GET case 3 error)
    set(file ${TEST_OUT}/realtime_gpu_showcase_${name}.pfm)
    vkplay_run_test(realtime_gpu_showcase_${name} CODE 0 ARGS ${realtime_view} --camera ${pose} --path ${path} --frames 64
        --set renderer=2 --set upscaler=1 --screenshot ${file})
    set_tests_properties(realtime_gpu_showcase_${name} PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP realtime_gpu_showcase_${name})
    add_test(NAME realtime_gpu_showcase_${name}_content COMMAND compare_light ${file} ${TEST_OUT}/realtime_gpu_reference.pfm
        --exposure 1.5 --at-most ${error} --mean-within 0.05)
    set_tests_properties(realtime_gpu_showcase_${name}_content PROPERTIES FIXTURES_REQUIRED "realtime_gpu_showcase_${name};realtime_gpu_reference")
endforeach()
