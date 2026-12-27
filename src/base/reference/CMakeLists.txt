# The reference path tracer: CPU only, shares no code with the shaders.
include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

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

# What a lake looks like in one pixel: five facets for all of its waves, the sun in it, its edge.
add_executable(test_lake ../tests/test_lake.cpp)
target_link_libraries(test_lake PRIVATE vkplay_reference)
vkplay_shader_on_cpu(test_lake ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_lake_probe.slang ask_lake)
add_test(NAME lake_on_cpu COMMAND test_lake)
# 1003: neither water nor waves make a stone wet.
add_test(NAME lake_on_cpu_1003 COMMAND test_lake 1003)
set_tests_properties(lake_on_cpu_1003 PROPERTIES PASS_REGULAR_EXPRESSION "[1-9][0-9]* wrong")

# Water and the faces of glass: the shader's own code against this library's formulas, single rays and known numbers.
add_executable(test_water ../tests/test_water.cpp)
target_link_libraries(test_water PRIVATE vkplay_reference)
vkplay_shader_on_cpu(test_water ${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_water_probe.slang ask_water ask_face ask_shadow ask_foam)
add_test(NAME water_on_cpu COMMAND test_water)
# Seen to be wrong: 500 light goes straight on, 501 no tint, 502 no total reflection, 504 rings vanish at the walls,
# 505 light is not gathered, 506 the sun is not bent, 507 nor weakened, 513 petals are late, 514 shadows have the edges of still water, 516 foam jumps.
foreach(mistake 500 501 502 504 505 506 507 513 514 516)
    add_test(NAME water_on_cpu_${mistake} COMMAND test_water ${mistake})
    set_tests_properties(water_on_cpu_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "[1-9][0-9]* wrong")
endforeach()

# The tracer on scenes whose answer is known without it. --precision: too few
# samples must not count as "right".
foreach(case floor:200000:0.0025 floor_uniform:200000:0.0025 floor_corrected:200000:0.0025 furnace:200000:0.004
        sphere:60000:0.005 sphere_lambert:60000:0.005 squares:1000000:0.003 squares_lambert:1000000:0.003 mirror:4000000:0.0002
        panes_sun:400000:0.0008 panes_wall:1000000:0.0006 panes_white:400000:0.0012 panes_lamp:4000000:0.0025
        clear_slab:1000000:0.002 clear_white:20000:0.001 clear_glow:200000:0.002 clear_pool_lambert:1000000:0.002 clear_sun_lambert:4000000:0.006
        leaves_sun:20000:0.0005 leaves_white:60000:0.004 round:4000:0.0005 round_lambert:4000:0.0005)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 name)
    list(GET case 1 samples)
    list(GET case 2 precision)
    add_test(NAME reference_exact_${name} COMMAND reference exact ${name} ${scenes} --samples ${samples} --precision ${precision})
endforeach()
# The same with directions chosen evenly: nothing in common with the usual
# way of choosing but the answer.
foreach(name squares sphere leaves_white)
    add_test(NAME reference_exact_${name}_evenly COMMAND reference exact ${name} ${scenes} --uniform --samples 60000 --precision 0.01)
endforeach()
# These answers notice mistakes too.
add_test(NAME reference_exact_notices COMMAND reference exact sphere_lambert ${scenes} --mistake 3 --samples 20000)
set_tests_properties(reference_exact_notices PROPERTIES PASS_REGULAR_EXPRESSION "sphere_lambert: WRONG")
foreach(pair 14:panes_wall 14:panes_white 15:panes_sun 16:clear_slab 17:clear_slab 17:clear_pool_lambert 18:clear_glow 19:leaves_sun 19:leaves_white 20:leaves_sun 21:round 21:round_lambert)
    string(REPLACE ":" ";" pair ${pair})
    list(GET pair 0 mistake)
    list(GET pair 1 name)
    add_test(NAME reference_exact_notices_${mistake}_${name} COMMAND reference exact ${name} ${scenes} --mistake ${mistake} --samples 100000)
    set_tests_properties(reference_exact_notices_${mistake}_${name} PROPERTIES PASS_REGULAR_EXPRESSION "${name}: WRONG")
endforeach()

# book-begin: reference-tests
# reference_check(<test> <command> <scene> <samples> [number of a mistake])
function(reference_check test command name samples)
    reference_scene(scene ${name})
    add_test(NAME ${test} COMMAND reference ${command} ${ARGN} ${scenes}/${scene_file}.gltf ${scene_pose} ${references}/${name}
        --light ${scene_light} ${scene_options} --samples ${samples} ${REFERENCE_FEW_${name}})
endfunction()

# The committed pictures are what this program computes from the committed
# scenes: a few pixels, in full.
foreach(name ${REFERENCE_SCENES} ${REFERENCE_PLAIN_SCENES})
    reference_check(reference_is_current_${name} verify ${name} ${REFERENCE_SAMPLES})
endforeach()
# With other random numbers and fewer samples, the same picture must pass ...
# So few samples leave the scenes with small lights, met by chance, too noisy
# to find a bias of 0.5 %. There 2.5 % must do.
set(REFERENCE_FEW_squares --must-find 0.025)
set(REFERENCE_FEW_squares2 --must-find 0.025)
set(REFERENCE_FEW_panel --must-find 0.025)
set(REFERENCE_FEW_lamps --must-find 0.025)
set(REFERENCE_FEW_lamps1 --must-find 0.025)
set(REFERENCE_FEW_lamps_day --must-find 0.025)
set(REFERENCE_FEW_lamps_day2 --must-find 0.025)
set(REFERENCE_FEW_panes_metal --must-find 0.01)
set(REFERENCE_FEW_glass --must-find 0.025)
set(REFERENCE_FEW_glass_night --must-find 0.08)
set(REFERENCE_FEW_bottles --must-find 0.05)
set(REFERENCE_FEW_bottles_night --must-find 0.05)
set(REFERENCE_FEW_leaves_night --must-find 0.15)      # 128 samples hardly find its lamp
set(REFERENCE_FEW_leaves_behind --must-find 0.006)    # 128 samples find 0.501 %
set(REFERENCE_FEW_bodies --must-find 0.03)            # nor these balls: 2.892 %
foreach(name ${REFERENCE_SCENES} ${REFERENCE_PLAIN_SCENES})
    reference_check(reference_passes_${name} catch ${name} 128 0)
endforeach()
# ... and one with a mistake must not, in the scene where it shows most.
# `reference mistakes` lists what the numbers mean.
foreach(pair 1:sphere 2:corner 3:sphere 4:floor 5:corner 6:corner2 7:sheet 8:sheet 9:sheet 10:sheet 11:sheet 12:floor 14:panes 15:glass)
    string(REPLACE ":" ";" pair ${pair})
    list(GET pair 0 mistake)
    list(GET pair 1 name)
    reference_check(reference_catches_${mistake}_${name} catch ${name} 128 ${mistake})
endforeach()
# 270 is wrong by 0.5 % in every region: no region stands out, but all together do.
reference_check(reference_catches_270_corner catch corner 64 270)
# book-end: reference-tests

# The same through files, as the renderer's pictures will arrive.
reference_scene(scene corner)
foreach(mistake 0 9)
    set(file ${TEST_OUT}/reference_simulated_${mistake})
    add_test(NAME reference_simulated_${mistake} COMMAND reference render ${scenes}/corner.gltf ${scene_pose} ${file}
        --light ${scene_light} ${scene_options} --size ${REFERENCE_SIZE} --samples 128 --seed 77 --mistake ${mistake})
    add_test(NAME reference_simulated_${mistake}_content COMMAND reference compare ${file}.pfm ${references}/corner)
    set_tests_properties(reference_simulated_${mistake} PROPERTIES FIXTURES_SETUP reference_simulated_${mistake})
    set_tests_properties(reference_simulated_${mistake}_content PROPERTIES FIXTURES_REQUIRED reference_simulated_${mistake})
endforeach()
set_tests_properties(reference_simulated_9_content PROPERTIES PASS_REGULAR_EXPRESSION "pictures DIFFER")

# All of these use up to 8 threads.
get_property(tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${tests} PROPERTIES PROCESSORS 8 TIMEOUT 60)
