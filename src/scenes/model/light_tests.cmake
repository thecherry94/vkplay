# Lamps chosen on purpose (base/light_list.h). They must change the noise and
# nothing else, so every picture is judged by the references of the path tracer
# on the CPU, which finds lamps by chance only and shares no code with this
# one. Included after path_tests.cmake and reference_tests.cmake.
#
# Labels, in the order in which to try them on a GPU after a change:
#   ctest -j1 -L lamps_1_reference   pathtrace.slang
#   ctest -j1 -L lamps_2_fast        pathfast.slang
set(LAMPS_REFERENCE "lights=1")
set(LAMPS_FAST "lights=1;fast=1")

# "agree" says little about a noisy picture. So it must also be one in which 1 %
# too much or too little light would have been noticed (--must-find).
set(LAMPS_agree "pictures agree")
set(LAMPS_DIFFER "pictures DIFFER")

# lamp_picture(<devices> <name> <reference scene> <samples> <verdict: agree or DIFFER> [name=value ...])
function(lamp_picture devices name scene samples verdict)
    reference_scene(scene ${scene})
    set(settings --set bounces=16)
    if(scene_options MATCHES "--bounces;([0-9]+)")
        set(settings --set bounces=${CMAKE_MATCH_1})
    endif()
    foreach(setting ${ARGN})
        list(APPEND settings --set ${setting})
    endforeach()
    foreach(device ${devices})
        set(test lamps_${name})
        set(file ${TEST_OUT}/lamps_${device}_${name}.pfm)
        if(device STREQUAL "cpu")
            add_test(NAME path_cpu_${test} COMMAND path_on_cpu ${REFERENCE_MODELS}/${scene_file}.gltf ${scene_pose} ${file} --size ${REFERENCE_SIZE}
                --set sky=0 --set sun_strength=0 --set samples=${samples} ${settings})
            set_tests_properties(path_cpu_${test} PROPERTIES PASS_REGULAR_EXPRESSION " 0 paths dropped.*wrote" TIMEOUT 180)
        else()
            pathtrace_picture(path_gpu_${test} ${scene} ${file} ${settings})
            set(label lamps_1_reference)
            if("fast=1" IN_LIST ARGN)
                set(label lamps_2_fast)
            endif()
            set_tests_properties(path_gpu_${test} PROPERTIES LABELS ${label} FIXTURES_REQUIRED "light_list;fast_rays")
        endif()
        add_test(NAME path_${device}_${test}_content COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${scene} --must-find 0.01)
        set_tests_properties(path_${device}_${test} PROPERTIES FIXTURES_SETUP path_${device}_${test})
        set_tests_properties(path_${device}_${test}_content PROPERTIES FIXTURES_REQUIRED path_${device}_${test}
            PASS_REGULAR_EXPRESSION "${LAMPS_${verdict}}")
    endforeach()
endfunction()

# book-begin: lamp-tests
# `squares` and `sphere` have an answer known without tracing (reference_exact_*
# proves the references). `lamps` has every awkward kind of lamp.
lamp_picture("cpu;gpu" by_chance lamps 1024 agree lights=0)
lamp_picture("cpu;gpu" by_chance_last lamps1 1024 agree lights=0)
foreach(way REFERENCE FAST)
    string(TOLOWER ${way} name)
    lamp_picture("cpu;gpu" ${name}_one lamps 1024 agree ${LAMPS_${way}} light_candidates=1)
    lamp_picture("cpu;gpu" ${name}_eight lamps 1024 agree ${LAMPS_${way}} light_candidates=8)
    lamp_picture("cpu;gpu" ${name}_squares squares 1024 agree ${LAMPS_${way}} light_candidates=4)
    lamp_picture("cpu;gpu" ${name}_sphere sphere 512 agree ${LAMPS_${way}} light_candidates=4)
    lamp_picture("cpu;gpu" ${name}_panel panel 1024 agree ${LAMPS_${way}} light_candidates=8)
    # Light scattered once or twice only: the lamp that the last surface
    # chooses and the one that the last bounce hits must share as well.
    lamp_picture("cpu;gpu" ${name}_last lamps1 1024 agree ${LAMPS_${way}} light_candidates=8)
    lamp_picture("cpu;gpu" ${name}_last_sphere sphere1 512 agree ${LAMPS_${way}} light_candidates=4)
    lamp_picture("cpu;gpu" ${name}_last_squares squares2 1024 agree ${LAMPS_${way}} light_candidates=4)
    # A table for each region of the scene.
    lamp_picture("cpu;gpu" ${name}_regions lamps 1024 agree ${LAMPS_${way}} light_regions=1 light_candidates=2)
    lamp_picture("cpu;gpu" ${name}_regions_panel panel 1024 agree ${LAMPS_${way}} light_regions=1 light_candidates=2)
    # What a region prefers is not taken into account.
    lamp_picture("cpu;gpu" ${name}_break_141 lamps 1024 DIFFER ${LAMPS_${way}} light_regions=1 light_candidates=2 break=141)
    # Deliberate mistakes (lights.slang): lamps counted twice; the angle at the
    # lamp forgotten; all lamps taken for equally likely; the mean of the
    # candidates not taken.
    foreach(mistake 80 81 82 83)
        lamp_picture("cpu;gpu" ${name}_break_${mistake} lamps 1024 DIFFER ${LAMPS_${way}} light_candidates=8 break=${mistake})
    endforeach()
endforeach()
# book-end: lamp-tests

# Without lamps nothing changes, bit for bit.
foreach(fast 0 1)
    foreach(lights 0 1)
        path_picture(no_lamps_${fast}_${lights} PATH_WIDE "cpu;gpu" 160x90 samples=2 lights=${lights} fast=${fast})
    endforeach()
    foreach(device cpu gpu)
        path_file(first ${device} no_lamps_${fast}_0)
        path_file(second ${device} no_lamps_${fast}_1)
        add_test(NAME path_${device}_no_lamps_${fast}_nothing_changes COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
        set_tests_properties(path_${device}_no_lamps_${fast}_nothing_changes PROPERTIES
            FIXTURES_REQUIRED "path_${device}_no_lamps_${fast}_0;path_${device}_no_lamps_${fast}_1")
    endforeach()
endforeach()
