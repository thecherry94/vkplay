# The reference path tracer: CPU only, shares no code with the shaders.
#
# Optimised in debug builds too: it is nothing but arithmetic, and thirty
# times slower otherwise. Asserts and checked containers stay on. (/RTC1
# cannot be combined with optimisation.)
if(MSVC)
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REPLACE "/Od" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REPLACE "/Ob0" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(APPEND CMAKE_CXX_FLAGS_DEBUG " /O2 /Ob2")
else()
    string(APPEND CMAKE_CXX_FLAGS_DEBUG " -O2")
endif()

add_library(vkplay_reference STATIC material.cpp scene.cpp tracer.cpp exact.cpp compare.cpp)
target_link_libraries(vkplay_reference PUBLIC vkplay_base)

add_executable(reference reference_tool.cpp)
target_link_libraries(reference PRIVATE vkplay_reference)

# ---- Tests: CPU only --------------------------------------------------------
include(scenes.cmake)
set(scenes ${CMAKE_SOURCE_DIR}/assets/models/reference)
set(references ${CMAKE_SOURCE_DIR}/tests/references)

add_executable(test_reference ../tests/test_reference.cpp)
target_link_libraries(test_reference PRIVATE vkplay_reference)
add_test(NAME reference_parts COMMAND test_reference ${scenes} ${TEST_OUT}/runs/reference_parts)

# The tracer on scenes whose answer is known without it. --precision: too few
# samples must not count as "right".
foreach(case floor:200000:0.0025 floor_uniform:200000:0.0025 floor_corrected:200000:0.0025 furnace:200000:0.004
        sphere:60000:0.005 sphere_lambert:60000:0.005 squares:1000000:0.003 squares_lambert:1000000:0.003 mirror:200000:0.0005)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 samples)
    list(GET case 2 precision)
    add_test(NAME reference_exact_${name} COMMAND reference exact ${name} ${scenes} --samples ${samples} --precision ${precision})
endforeach()
# The same with directions chosen evenly: nothing in common with the usual
# way of choosing but the answer.
foreach(name squares sphere)
    add_test(NAME reference_exact_${name}_evenly COMMAND reference exact ${name} ${scenes} --uniform --samples 60000 --precision 0.01)
endforeach()
# These answers notice mistakes too.
add_test(NAME reference_exact_notices COMMAND reference exact sphere_lambert ${scenes} --mistake 3 --samples 20000)
set_tests_properties(reference_exact_notices PROPERTIES PASS_REGULAR_EXPRESSION "sphere_lambert: WRONG")

# book-begin: reference-tests
# reference_check(<test> <command> <scene> <samples> [number of a mistake])
function(reference_check test command name samples)
    reference_scene(scene ${name})
    add_test(NAME ${test} COMMAND reference ${command} ${ARGN} ${scenes}/${scene_file}.gltf ${scene_pose} ${references}/${name}
        --light ${scene_light} ${scene_options} --samples ${samples})
endfunction()

# The committed pictures are what this program computes from the committed
# scenes: a few pixels, in full.
foreach(name ${REFERENCE_SCENES} ${REFERENCE_PLAIN_SCENES})
    reference_check(reference_is_current_${name} verify ${name} ${REFERENCE_SAMPLES})
endforeach()
# With other random numbers and fewer samples, the same picture must pass ...
foreach(name ${REFERENCE_SCENES} ${REFERENCE_PLAIN_SCENES})
    reference_check(reference_passes_${name} catch ${name} 128 0)
endforeach()
# ... and one with a mistake must not, in the scene where it shows most.
# `reference mistakes` lists what the numbers mean.
foreach(pair 1:sphere 2:corner 3:sphere 4:floor 5:corner 6:corner2 7:sheet 8:sheet 9:sheet 10:sheet 11:sheet 12:floor)
    string(REPLACE ":" ";" pair ${pair})
    list(GET pair 0 mistake)
    list(GET pair 1 name)
    reference_check(reference_catches_${mistake}_${name} catch ${name} 128 ${mistake})
endforeach()
# book-end: reference-tests

# The same through files, as the renderer's pictures will arrive.
reference_scene(scene corner)
foreach(mistake 0 9)
    set(file ${TEST_OUT}/reference_simulated_${mistake})
    add_test(NAME reference_simulated_${mistake} COMMAND reference render ${scenes}/corner.gltf ${scene_pose} ${file}
        --light ${scene_light} --size ${REFERENCE_SIZE} --samples 128 --seed 77 --mistake ${mistake})
    add_test(NAME reference_simulated_${mistake}_content COMMAND reference compare ${file}.pfm ${references}/corner)
    set_tests_properties(reference_simulated_${mistake} PROPERTIES FIXTURES_SETUP reference_simulated_${mistake})
    set_tests_properties(reference_simulated_${mistake}_content PROPERTIES FIXTURES_REQUIRED reference_simulated_${mistake})
endforeach()
set_tests_properties(reference_simulated_9_content PROPERTIES PASS_REGULAR_EXPRESSION "pictures DIFFER")

# All of these use up to 8 threads.
get_property(tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${tests} PROPERTIES PROCESSORS 8 TIMEOUT 60)
