# Lamps that travel, change, appear and vanish (base/free_lamps.h), in a room that nothing else lights. Whether the right lamps are chosen, and what each
# counts for, is asked without any picture by free_lamps_on_cpu; here all passes together are held against the reference, which looks at every lamp.
# Included after realtime_tests.cmake.
set(FREE_ROOM ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf 0,1.5,3.5,0,0)
set(FREE_DARK --size 96x56 --set sky=0 --set sun_strength=0)

# free_same(<test> <verdict: ok or WRONG> <picture> <truth> <fixtures...>). FREE_NOISE: how far single pixels may be apart, in steps of 255; FREE_MEAN: the mean light.
set(FREE_NOISE 3)
set(FREE_MEAN 0.01)
function(free_same test verdict picture truth)
    add_test(NAME ${test} COMMAND compare_light ${TEST_OUT}/${picture}.pfm ${TEST_OUT}/${truth}.pfm --exposure -1 --at-most ${FREE_NOISE} --mean-within ${FREE_MEAN})
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED "${ARGN}" PASS_REGULAR_EXPRESSION "light ${verdict}")
endfunction()

list(GET FREE_ROOM 0 free_model)
list(GET FREE_ROOM 1 free_pose)
foreach(which few many)
    set(lamps --lamps ${CMAKE_SOURCE_DIR}/tests/lamps/${which}.txt)
    foreach(fast 0 1)
        add_test(NAME path_cpu_free_${which}_${fast} COMMAND path_on_cpu ${FREE_ROOM} ${TEST_OUT}/path_cpu_free_${which}_${fast}.pfm ${FREE_DARK} ${lamps}
            --set samples=512 --set bounces=8 --set time=1 --set fast=${fast})
        set_tests_properties(path_cpu_free_${which}_${fast} PROPERTIES FIXTURES_SETUP path_cpu_free_${which}_${fast} PROCESSORS 4 TIMEOUT 600)
        vkplay_run_test(path_gpu_free_${which}_${fast} CODE 0 REGEX "0 paths dropped" ARGS --model ${free_model} --validate --camera ${free_pose} ${FREE_DARK} ${lamps} --set renderer=1
            --set samples=1024 --set bounces=8 --set time=1 --set fast=${fast} --screenshot ${TEST_OUT}/path_gpu_free_${which}_${fast}.pfm)
        set_tests_properties(path_gpu_free_${which}_${fast} PROPERTIES FIXTURES_SETUP path_gpu_free_${which}_${fast} RUN_SERIAL ON TIMEOUT 120)
    endforeach()
    free_same(path_cpu_free_${which}_fast_as_reference ok path_cpu_free_${which}_1 path_cpu_free_${which}_0 "path_cpu_free_${which}_0;path_cpu_free_${which}_1")
    foreach(fast 0 1)
        free_same(path_gpu_free_${which}_${fast}_as_on_cpu ok path_gpu_free_${which}_${fast} path_cpu_free_${which}_0 "path_cpu_free_${which}_0;path_gpu_free_${which}_${fast}")
    endforeach()
    foreach(mistake 0 963 964)
        set(name free_${which})
        set(verdict ok)
        if(mistake GREATER 0)
            set(name free_${which}_break_${mistake})
            set(verdict WRONG)
        endif()
        set(settings ${FREE_DARK} ${lamps} --set rt_sum=1 --set rt_bounces=8 --set rt_metal_bounces=0 --set time=1 --set break=${mistake})
        add_test(NAME realtime_cpu_${name} COMMAND realtime_on_cpu ${FREE_ROOM} ${settings} --exact 1 --frames 384 --out ${TEST_OUT}/realtime_cpu_${name}.pfm)
        set_tests_properties(realtime_cpu_${name} PROPERTIES FIXTURES_SETUP realtime_cpu_${name} PROCESSORS 8 TIMEOUT 900)
        # The G-buffer by rays. Drawn, so small a picture has black stretches in the first 255 frames on an RTX 3080 (driver 620.70.06), and none on the processor's driver. Colours and
        # normals are the same both ways, which leaves the depth; nobody has read it, and the cause is not known. Larger pictures (320x180 to 1920x1080) were right to 0.01 %.
        vkplay_run_test(realtime_gpu_${name} CODE 0 ARGS --model ${free_model} --camera ${free_pose} --validate --set renderer=2 --set view_rays=1 ${settings} --set samples=1024
            --screenshot ${TEST_OUT}/realtime_gpu_${name}.pfm)
        set_tests_properties(realtime_gpu_${name} PROPERTIES FIXTURES_SETUP realtime_gpu_${name} RUN_SERIAL ON TIMEOUT 120)
        free_same(realtime_cpu_${name}_as_reference ${verdict} realtime_cpu_${name} path_cpu_free_${which}_0 "realtime_cpu_${name};path_cpu_free_${which}_0")
        free_same(realtime_gpu_${name}_as_reference ${verdict} realtime_gpu_${name} path_cpu_free_${which}_0 "realtime_gpu_${name};path_cpu_free_${which}_0")
    endforeach()
endforeach()

# The light on what one sees goes past the denoiser (`lamps_apart`): laid over the picture, it must be the same light. The mean of many noisy pictures, since
# the exact sum knows no second way. 972: the same share is missing of all colours, so that where a red lamp is blocked and a blue one is not, the shadow is grey.
add_test(NAME path_cpu_free_colours_0 COMMAND path_on_cpu ${FREE_ROOM} ${TEST_OUT}/path_cpu_free_colours_0.pfm ${FREE_DARK} --lamps ${CMAKE_SOURCE_DIR}/tests/lamps/colours.txt --set time=1 --set samples=512 --set bounces=8)
set(FREE_MEAN 0.02)     # neighbours are asked at least 1.2 pixels away, and here that is a fiftieth of the picture: some light gets into dark corners. Found: 0.4 to 0.9 %
set_tests_properties(path_cpu_free_colours_0 PROPERTIES FIXTURES_SETUP path_cpu_free_colours_0 PROCESSORS 4 TIMEOUT 600)
set(FREE_NOISE 7)
foreach(case few many colours colours_break_972)
    string(REGEX REPLACE "_break.*" "" which ${case})
    set(mistake 0)
    set(verdict ok)
    if(case MATCHES "_break_([0-9]+)")
        set(mistake ${CMAKE_MATCH_1})
        set(verdict WRONG)
    endif()
    set(name realtime_cpu_free_apart_${case})
    set(FREE_NOISE 7)
    if(which STREQUAL "colours")
        set(FREE_NOISE 2.35)        # 1.94, and 2.78 with grey shadows
    endif()
    add_test(NAME ${name} COMMAND realtime_on_cpu ${FREE_ROOM} ${FREE_DARK} --lamps ${CMAKE_SOURCE_DIR}/tests/lamps/${which}.txt --exact 1 --set lamps_apart=1 --set rt_bounces=8
        --set rt_metal_bounces=0 --set rt_mirrors=0 --set denoise=0 --set fast=0 --set jitter=1 --set time=1 --set break=${mistake} --frames 192 --noise 192 --mean ${TEST_OUT}/${name}.pfm)
    set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name} PROCESSORS 8 TIMEOUT 900)
    free_same(${name}_as_reference ${verdict} ${name} path_cpu_free_${which}_0 "${name};path_cpu_free_${which}_0")
endforeach()

set(FREE_NOISE 3)
set(FREE_MEAN 0.01)

# Two balls that glow and are the bodies of lamps, over a rough floor, one like water and one of metal. The reference finds the balls by chance and has never heard of the
# lamps. 966: light of a lamp counts, and that of its body as well.
foreach(fast 0 1)
    foreach(mistake 0 966)
        set(name free_bodies_${fast})
        set(verdict agree)
        if(mistake GREATER 0)
            set(name ${name}_break_${mistake})
            set(verdict DIFFER)
        endif()
        lamp_picture("cpu;gpu" ${name} bodies 1024 ${verdict} fast=${fast} break=${mistake})
    endforeach()
endforeach()

# By day: the sun shines into the room, and most rays to the lamps are sent now and then only (rt_seldom_lamps makes that more seldom than usual). 969: and count once.
set(free_day --size 96x56 --lamps ${CMAKE_SOURCE_DIR}/tests/lamps/few.txt --set sun_strength=0.3 --set sky=0.3 --set time=1)
add_test(NAME path_cpu_free_day COMMAND path_on_cpu ${FREE_ROOM} ${TEST_OUT}/path_cpu_free_day.pfm ${free_day} --set samples=512 --set bounces=8)
set_tests_properties(path_cpu_free_day PROPERTIES FIXTURES_SETUP path_cpu_free_day PROCESSORS 4 TIMEOUT 600)
foreach(mistake 0 969)
    set(name free_day_${mistake})
    set(verdict ok)
    if(mistake GREATER 0)
        set(verdict WRONG)
    endif()
    add_test(NAME realtime_cpu_${name} COMMAND realtime_on_cpu ${FREE_ROOM} ${free_day} --exact 1 --set rt_sum=1 --set rt_bounces=8 --set rt_metal_bounces=0 --set rt_seldom_lamps=30000 --set break=${mistake} --frames 512
        --out ${TEST_OUT}/realtime_cpu_${name}.pfm)
    set_tests_properties(realtime_cpu_${name} PROPERTIES FIXTURES_SETUP realtime_cpu_${name} PROCESSORS 8 TIMEOUT 900)
    free_same(realtime_cpu_${name}_as_reference ${verdict} realtime_cpu_${name} path_cpu_free_day "realtime_cpu_${name};path_cpu_free_day")
endforeach()

# What NVIDIA's network makes of lamps that change nobody has promised, so each new version of it has to pass here, in the umbrella mender's lane (tools/films/late_light.py).
find_package(Python3 3.9 COMPONENTS Interpreter)
if(VKPLAY_DLSS_RR AND Python3_Interpreter_FOUND)
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy" RESULT_VARIABLE without_numpy OUTPUT_QUIET ERROR_QUIET)
endif()
set(free_lane ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
if(VKPLAY_DLSS_RR AND Python3_Interpreter_FOUND AND NOT without_numpy)
    set(free_lane --model ${free_lane}/night_alley.gltf --environment ${free_lane}/night_sky.hdr --camera 0.1,1.6,4.6,0,-6 --size 640x360 --set sun_strength=0 --set renderer=2 --set upscaler=3 --set quality=1)
    # Two lamps change places again and again. Past the denoiser that must not be seen, and nothing else may flicker there. 975: sharp highlights go that
    # way, too, and on thin rails they flash.
    foreach(mistake 0 975)
        set(film ${TEST_OUT}/free_overtaking_${mistake})
        file(MAKE_DIRECTORY ${film})
        vkplay_run_test(free_gpu_overtaking_${mistake} CODE 0 ARGS ${free_lane} --lamps ${CMAKE_SOURCE_DIR}/tests/lamps/overtaking.txt --set lamps_apart=1 --set break=${mistake} --frames 96 --record 48
            --screenshot ${film}/f.pfm)
        set_tests_properties(free_gpu_overtaking_${mistake} PROPERTIES FIXTURES_SETUP free_overtaking_${mistake} RUN_SERIAL ON TIMEOUT 120)
        set(files "")
        foreach(frame RANGE 48 95)
            list(APPEND files ${film}/f_00${frame}.pfm)
        endforeach()
        add_test(NAME free_gpu_overtaking_${mistake}_is_calm COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/films/late_light.py flicker 24 ${files} --at-most 3.5)
        set_tests_properties(free_gpu_overtaking_${mistake}_is_calm PROPERTIES FIXTURES_REQUIRED free_overtaking_${mistake})
    endforeach()
    set_tests_properties(free_gpu_overtaking_975_is_calm PROPERTIES PASS_REGULAR_EXPRESSION "WRONG")

    # How late the light of a lamp is that is carried down the lane at 6 m/s: behind the denoiser some frames, past it fewer.
    foreach(way usual apart)
        set(passing ${free_lane} --lamps ${CMAKE_SOURCE_DIR}/tests/lamps/passing.txt)
        set(most 8)
        if(way STREQUAL "apart")
            list(APPEND passing --set lamps_apart=1)
            set(most 3.8)
        endif()
        set(late ${TEST_OUT}/free_passing_${way})
        vkplay_run_test(free_gpu_passing_${way} CODE 0 ARGS ${passing} --frames 61 --screenshot ${late}_film.pfm)
        vkplay_run_test(free_gpu_passing_${way}_still CODE 0 ARGS ${passing} --set time=1 --frames 60 --screenshot ${late}_still.pfm)
        vkplay_run_test(free_gpu_passing_${way}_before CODE 0 ARGS ${passing} --set time=0.75 --frames 60 --screenshot ${late}_before.pfm)
        foreach(run "" _still _before)
            set_tests_properties(free_gpu_passing_${way}${run} PROPERTIES FIXTURES_SETUP free_passing_${way} RUN_SERIAL ON TIMEOUT 120)
        endforeach()
        add_test(NAME free_gpu_passing_${way}_in_time COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/films/late_light.py late ${late}_film.pfm ${late}_still.pfm ${late}_before.pfm 15 --at-most ${most})
        set_tests_properties(free_gpu_passing_${way}_in_time PROPERTIES FIXTURES_REQUIRED free_passing_${way})
    endforeach()
endif()
