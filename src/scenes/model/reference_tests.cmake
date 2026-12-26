# The path tracer on the GPU, judged by the one on the CPU (src/base/reference)
# and by scenes whose answer is known. Uses these options of vkplay:
#   --set renderer=1 --set samples=N --set bounces=N
#   --screenshot <file>.pfm    linear light (base/hdr_readback.h, base/pfm.h)
#   --environment <file>.hdr   light from a file
#   --set seed=N               other random numbers (for the second picture)
include(${CMAKE_SOURCE_DIR}/src/base/reference/scenes.cmake)
set(REFERENCE_MODELS ${CMAKE_SOURCE_DIR}/assets/models/reference)
set(REFERENCE_PICTURES ${CMAKE_SOURCE_DIR}/tests/references)
set(PATHTRACE_SAMPLES 4096)
set(PATHTRACE_SAMPLES_glass_night 12288)     # small lamps, partly met by chance: with 4096 no bias below 0.72 % can be found

set(PATHTRACE_LIGHT_sun+sky "")
set(PATHTRACE_LIGHT_sky --set sun_strength=0)
set(PATHTRACE_LIGHT_dark --set sun_strength=0 --environment ${REFERENCE_MODELS}/black.hdr)
set(PATHTRACE_LIGHT_white --set sun_strength=0 --environment ${REFERENCE_MODELS}/white.hdr)

# pathtrace_picture(<test> <scene> <file> [extra vkplay args...])
function(pathtrace_picture test name file)
    reference_scene(scene ${name})
    set(limit --set bounces=16)   # not the default of 8
    if("--bounces" IN_LIST scene_options)
        list(FIND scene_options "--bounces" at)
        math(EXPR at "${at} + 1")
        list(GET scene_options ${at} bounces)
        set(limit --set bounces=${bounces})
    endif()
    if("--sun-size" IN_LIST scene_options)
        list(FIND scene_options "--sun-size" at)
        math(EXPR at "${at} + 1")
        list(GET scene_options ${at} size)
        list(APPEND limit --set sun_size=${size} --set sun_by_chance=1)
    endif()
    set(samples ${PATHTRACE_SAMPLES})
    if(DEFINED PATHTRACE_SAMPLES_${name})
        set(samples ${PATHTRACE_SAMPLES_${name}})
    endif()
    vkplay_run_test(${test} CODE 0
        ARGS --model ${REFERENCE_MODELS}/${scene_file}.gltf --validate --size ${REFERENCE_SIZE} --camera ${scene_pose}
             --set renderer=1 --set samples=${samples} ${PATHTRACE_LIGHT_${scene_light}} ${limit} --screenshot ${file} ${ARGN})
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} RUN_SERIAL ON TIMEOUT 120)
endfunction()

# Texture units turn sRGB into linear light with a limited precision, each GPU
# its own. Seen: 188 becomes 0.5039 instead of 0.5029 on the RTX 2000 Ada, 128
# becomes 0.2163 instead of 0.2159 on the Intel GPU, 0.2 % too much. In the
# scenes with colour textures a region is allowed that and a little more. The
# picture as a whole is not: seen on the RTX 2000 Ada, 0.013 % in floor and
# 0.041 % in sheet. (On another GPU the 0.05 % are still to be confirmed.)
set(PATHTRACE_ALLOWANCE_floor --region-allowance 0.0025)
set(PATHTRACE_ALLOWANCE_sheet --allowance 0.0005 --region-allowance 0.0025)
set(PATHTRACE_ALLOWANCE_leaves_night --must-find 0.015)                          # its lamp is small
set(PATHTRACE_ALLOWANCE_clear --allowance 0.001 --region-allowance 0.0025)       # see PATH_CPU_FEW_clear
set(PATHTRACE_ALLOWANCE_glass --allowance 0.0005 --region-allowance 0.0025)      # one of its panes has a picture

# Each scene: the renderer's picture must be the reference but for noise.
foreach(name ${REFERENCE_SCENES})
    set(file ${TEST_OUT}/pathtrace_${name}.pfm)
    pathtrace_picture(pathtrace_${name} ${name} ${file})
    add_test(NAME pathtrace_${name}_is_right COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${name} ${PATHTRACE_ALLOWANCE_${name}})
    set_tests_properties(pathtrace_${name}_is_right PROPERTIES FIXTURES_REQUIRED pathtrace_${name})
endforeach()

# Its fast twin on the card. What there is in a scene is told to that shader when it is made, a bit for each kind of thing; the tests on the
# processor below ask while they run, and so cannot notice a bit that never gets there. That was so for leaves: with fast=1 no light went through them.
# And for clear bodies the slow shader was taken without a word, for a day: so it must not be the same picture to the last bit, either.
foreach(name leaves panes bottles bottles_night clear round)
    set(file ${TEST_OUT}/pathtrace_fast_${name}.pfm)
    pathtrace_picture(pathtrace_fast_${name} ${name} ${file} --set fast=1 --set fast_cones=0)
    add_test(NAME pathtrace_fast_${name}_is_right COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${name} ${PATHTRACE_ALLOWANCE_${name}})
    set_tests_properties(pathtrace_fast_${name}_is_right PROPERTIES FIXTURES_REQUIRED pathtrace_fast_${name})
    add_test(NAME pathtrace_fast_${name}_is_another COMMAND ${CMAKE_COMMAND} -E compare_files ${file} ${TEST_OUT}/pathtrace_${name}.pfm)
    set_tests_properties(pathtrace_fast_${name}_is_another PROPERTIES FIXTURES_REQUIRED "pathtrace_fast_${name};pathtrace_${name}" WILL_FAIL ON)
endforeach()

# The same without a GPU (cpu/path_on_cpu.cpp), with fewer samples: the shader
# is the renderer's own, only rays and textures are done another way. Where
# things glow it takes more samples, since lamps are met by chance. Where they
# are small, even those cannot show a bias of 0.5 %, but 1 % (compare.h). They
# are chosen on purpose in light_tests.cmake.
set(PATH_CPU_LIGHT_sun+sky "")
set(PATH_CPU_LIGHT_sky --set sun_strength=0)
set(PATH_CPU_LIGHT_dark --set sun_strength=0 --set sky=0)
# For scenes that are all white metal, which is what `furnace` makes of others
# (and mirrors that light cannot leave in 16 bounces of a box in `furnace`);
# and the light that stb_image makes of white.hdr.
set(PATH_CPU_LIGHT_white --set sun_strength=0 --set furnace=1 --set sky=1.00390625)
set(PATH_CPU_FEW_squares --must-find 0.01)
set(PATH_CPU_FEW_squares2 --must-find 0.01)
set(PATH_CPU_FEW_panel --must-find 0.01)
set(PATH_CPU_FEW_bumps --must-find 0.01)
set(PATH_CPU_FEW_glass --must-find 0.01)
set(PATH_CPU_FEW_glass_night --must-find 0.015)
set(PATH_CPU_FEW_bottles --must-find 0.015)
set(PATH_CPU_FEW_clear --allowance 0.001)       # 500 m from the origin rays start a third of a millimetre off; so much less water
set(PATH_CPU_FEW_bottles_night --must-find 0.015)
set(PATH_CPU_FEW_leaves_night --must-find 0.015)
# path_cpu_reference(<name of the test> <scene> <samples> [name=value ...])
function(path_cpu_reference which name samples)
    reference_scene(scene ${name})
    list(FIND scene_options "--bounces" at)
    math(EXPR at "${at} + 1")
    list(GET scene_options ${at} bounces)
    set(settings "")
    set(sun "")
    if("--sun-size" IN_LIST scene_options)
        list(FIND scene_options "--sun-size" at)
        math(EXPR at "${at} + 1")
        list(GET scene_options ${at} size)
        set(sun sun_size=${size} sun_by_chance=1)
    endif()
    foreach(setting samples=${samples} bounces=${bounces} ${sun} ${ARGN})
        list(APPEND settings --set ${setting})
    endforeach()
    set(test path_cpu_reference_${which})
    add_test(NAME ${test} COMMAND path_on_cpu ${REFERENCE_MODELS}/${scene_file}.gltf ${scene_pose} ${TEST_OUT}/${test}.pfm
        --size ${REFERENCE_SIZE} ${PATH_CPU_LIGHT_${scene_light}} ${settings})
    add_test(NAME ${test}_is_right COMMAND reference compare ${TEST_OUT}/${test}.pfm ${REFERENCE_PICTURES}/${name} ${PATH_CPU_FEW_${name}})
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} PROCESSORS 6 TIMEOUT 180
        PASS_REGULAR_EXPRESSION " 0 paths dropped, 0 rays cut off.*wrote")
    set_tests_properties(${test}_is_right PROPERTIES FIXTURES_REQUIRED ${test})
endfunction()
foreach(case floor:256 corner:256 corner2:256 mirror:256 sheet:256 relief:256 bumps:1024 metals:256 rough:256 furnace_rough:512
        sphere:1024 sphere1:1024 squares:1024 squares2:1024 panel:1024 panes:256 panes_metal:256)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    foreach(fast 0 1)
        path_cpu_reference(${name}_fast_${fast} ${case} fast=${fast} lights=0)
    endforeach()
endforeach()

# Glass with lamps chosen on purpose: is one behind a pane weighed right? In
# the reference and in its fast twin.
foreach(fast 0 1)
    path_cpu_reference(panes_metal_lamps_fast_${fast} panes_metal 256 fast=${fast})
    path_cpu_reference(glass_fast_${fast} glass 1024 fast=${fast})
    path_cpu_reference(glass_night_fast_${fast} glass_night 1024 fast=${fast})
endforeach()
# Leaves, and clear bodies.
foreach(fast 0 1)
    path_cpu_reference(leaves_fast_${fast} leaves 512 fast=${fast})
    path_cpu_reference(round_fast_${fast} round 512 fast=${fast})
    path_cpu_reference(leaves_night_fast_${fast} leaves_night 1024 fast=${fast})
    path_cpu_reference(bottles_fast_${fast} bottles 1024 fast=${fast})
    path_cpu_reference(bottles_night_fast_${fast} bottles_night 1024 fast=${fast})
    path_cpu_reference(clear_fast_${fast} clear 256 fast=${fast})
endforeach()

# In white light nothing may be seen. That needs no reference picture, and so
# it can judge what both path tracers share: the polynomials for the light
# between microfacets. Seen: they lose 0.26 % of furnace_rough as a whole and
# up to 1.7 % in a region (in the open box, where light meets them more than
# once), and never return too much. Smooth metals lose nothing. The bumpy floor
# loses 0.6 %, and up to 4.3 % where it is seen flattest. It lost 9 and 41 % when
# bumps could mirror into the ground (seen_normal in pbr.slang).
set(WHITE_furnace --region-allowance 0.001)
set(WHITE_furnace_rough --allowance 0.003 --region-allowance 0.02)
set(WHITE_bumps --allowance 0.007 --region-allowance 0.05 --must-find 0.01)
add_test(NAME path_cpu_reference_furnace_rough_is_white COMMAND reference compare
    ${TEST_OUT}/path_cpu_reference_furnace_rough_fast_0.pfm white ${WHITE_furnace_rough})
set_tests_properties(path_cpu_reference_furnace_rough_is_white PROPERTIES FIXTURES_REQUIRED path_cpu_reference_furnace_rough_fast_0)
foreach(name furnace furnace_rough bumps)
    set(white ${WHITE_${name}})
    add_test(NAME reference_${name}_is_white COMMAND reference compare ${REFERENCE_PICTURES}/${name}.pfm white ${white})
    add_test(NAME pathtrace_${name}_is_white COMMAND reference compare ${TEST_OUT}/pathtrace_${name}.pfm white ${white})
    set_tests_properties(pathtrace_${name}_is_white PROPERTIES FIXTURES_REQUIRED pathtrace_${name})
endforeach()

# Deliberate mistakes in the shader, <number of --set break>:<scene>. Fill in
# the shader's own numbers; src/base/reference/CMakeLists.txt shows which
# scene is best at which kind of mistake. A picture that is merely too noisy
# to judge does not count as caught: smooth metals make mistake 21 explode.
set(PATHTRACE_MISTAKES 20:floor 21:sphere 22:metals 23:sheet 24:floor 25:corner 26:corner 190:panes 191:panes 192:glass 193:glass 194:panes_metal 500:bottles_night 501:bottles_night 502:bottles_night 503:clear 536:leaves 537:leaves 538:leaves 780:round 781:round 782:round 784:round)
foreach(pair ${PATHTRACE_MISTAKES})
    string(REPLACE ":" ";" pair ${pair})
    list(GET pair 0 mistake)
    list(GET pair 1 name)
    path_cpu_reference(break_${mistake} ${name} 256 break=${mistake})
    set_tests_properties(path_cpu_reference_break_${mistake}_is_right PROPERTIES PASS_REGULAR_EXPRESSION "pictures DIFFER")
    set(file ${TEST_OUT}/pathtrace_break_${mistake}.pfm)
    pathtrace_picture(pathtrace_break_${mistake} ${name} ${file} --set break=${mistake})
    add_test(NAME pathtrace_break_${mistake}_is_caught COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${name} ${PATHTRACE_ALLOWANCE_${name}})
    set_tests_properties(pathtrace_break_${mistake}_is_caught PROPERTIES FIXTURES_REQUIRED pathtrace_break_${mistake}
        PASS_REGULAR_EXPRESSION "pictures DIFFER")   # not merely unreadable
endforeach()
