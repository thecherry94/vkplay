# The path tracer on the GPU, judged by the one on the CPU (src/base/reference)
# and by scenes whose answer is known. NOT INCLUDED YET. To switch it on, add
#     include(reference_tests.cmake)
# at the end of CMakeLists.txt here, once the program can do all of this:
#   --set renderer=1 --set samples=N --set bounces=N
#   --screenshot <file>.pfm    linear light (base/hdr_readback.h, base/pfm.h)
#   an environment from an .hdr file; the option is assumed to be
#   --environment <file> and is written in one place only, just below
#   --set seed=N               other random numbers (for the second picture)
include(${CMAKE_SOURCE_DIR}/src/base/reference/scenes.cmake)
set(REFERENCE_MODELS ${CMAKE_SOURCE_DIR}/assets/models/reference)
set(REFERENCE_PICTURES ${CMAKE_SOURCE_DIR}/tests/references)
set(PATHTRACE_SAMPLES 4096)

set(PATHTRACE_LIGHT_sun+sky "")
set(PATHTRACE_LIGHT_sky --set sun_strength=0)
set(PATHTRACE_LIGHT_dark --set sun_strength=0 --environment ${REFERENCE_MODELS}/black.hdr)
set(PATHTRACE_LIGHT_white --set sun_strength=0 --environment ${REFERENCE_MODELS}/white.hdr)

# pathtrace_picture(<test> <scene> <file> [extra vkplay args...])
function(pathtrace_picture test name file)
    reference_scene(scene ${name})
    set(limit "")
    if("--bounces" IN_LIST scene_options)
        list(FIND scene_options "--bounces" at)
        math(EXPR at "${at} + 1")
        list(GET scene_options ${at} bounces)
        set(limit --set bounces=${bounces})
    endif()
    vkplay_run_test(${test} CODE 0
        ARGS --model ${REFERENCE_MODELS}/${scene_file}.gltf --validate --size ${REFERENCE_SIZE} --camera ${scene_pose}
             --set renderer=1 --set samples=${PATHTRACE_SAMPLES} ${PATHTRACE_LIGHT_${scene_light}} ${limit} --screenshot ${file} ${ARGN})
    set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test} RUN_SERIAL ON TIMEOUT 120)
endfunction()

# Each scene: the renderer's picture must be the reference but for noise.
# The furnace must be white everywhere.
foreach(name ${REFERENCE_SCENES} furnace)
    set(file ${TEST_OUT}/pathtrace_${name}.pfm)
    pathtrace_picture(pathtrace_${name} ${name} ${file})
    set(reference ${REFERENCE_PICTURES}/${name})
    if(name STREQUAL "furnace")
        set(reference white)
    endif()
    add_test(NAME pathtrace_${name}_is_right COMMAND reference compare ${file} ${reference})
    set_tests_properties(pathtrace_${name}_is_right PROPERTIES FIXTURES_REQUIRED pathtrace_${name})
endforeach()

# Deliberate mistakes in the shader, <number of --set break>:<scene>. Fill in
# the shader's own numbers; src/base/reference/CMakeLists.txt shows which
# scene is best at which kind of mistake.
set(PATHTRACE_MISTAKES "")
foreach(pair ${PATHTRACE_MISTAKES})
    string(REPLACE ":" ";" pair ${pair})
    list(GET pair 0 mistake)
    list(GET pair 1 name)
    set(file ${TEST_OUT}/pathtrace_break_${mistake}.pfm)
    pathtrace_picture(pathtrace_break_${mistake} ${name} ${file} --set break=${mistake})
    add_test(NAME pathtrace_break_${mistake}_is_caught COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${name})
    set_tests_properties(pathtrace_break_${mistake}_is_caught PROPERTIES FIXTURES_REQUIRED pathtrace_break_${mistake}
        PASS_REGULAR_EXPRESSION "pictures DIFFER")   # not merely unreadable
endforeach()
