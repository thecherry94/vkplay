# Path-traced light in real time (--set renderer=2), judged against the
# committed references and against many samples of the same view. Included
# from CMakeLists.txt after reference_tests.cmake, whose scenes it uses.
#
#   realtime_cpu_*    the same shaders on the CPU (cpu/realtime_on_cpu.cpp)
#   realtime_gpu_*    the renderer
# From harmless to demanding: realtime_gpu_small, _signals_*, _is_*,
# _converges_*, _showcase_*.
add_executable(compare_light compare_light.cpp)
target_link_libraries(compare_light PRIVATE vkplay_base)

set(REALTIME_COURT --model ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf)
set(REALTIME_SUN --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53)

# ---- The mean of many frames is the reference -----------------------------
# book-begin: converges
# Light that is only noisy, not wrong, must have the right mean. No filter,
# one path per frame, a new place in the pixel each time. The allowance is for
# what the renderer rounds: light to 11 bits, roughness and colours to 8.
set(realtime_light_sun+sky "")
set(realtime_light_sky --set sun_strength=0)
set(realtime_light_dark --set sun_strength=0 --environment ${REFERENCE_MODELS}/black.hdr)
set(realtime_light_white --set sun_strength=0 --environment ${REFERENCE_MODELS}/white.hdr)

# realtime_converges(<scene> [number of a deliberate mistake])
function(realtime_converges name)
    reference_scene(scene ${name})
    set(bounces 16)
    if("--bounces" IN_LIST scene_options)
        list(FIND scene_options "--bounces" at)
        math(EXPR at "${at} + 1")
        list(GET scene_options ${at} bounces)
    endif()
    set(settings --size ${REFERENCE_SIZE} --set rt_sum=1 --set rt_bounces=${bounces} ${realtime_light_${scene_light}})
    set(end is_right)
    set(suffix ${name})
    if(ARGN)
        list(APPEND settings --set break=${ARGN})
        set(end is_caught)
        set(suffix break_${ARGN})
    endif()
    set(model ${REFERENCE_MODELS}/${scene_file}.gltf)
    set(cpu ${TEST_OUT}/realtime_cpu_${suffix}.pfm)
    set(gpu ${TEST_OUT}/realtime_gpu_${suffix}.pfm)
    add_test(NAME realtime_cpu_${suffix} COMMAND realtime_on_cpu ${model} ${scene_pose} ${settings} --frames 512 --out ${cpu})
    set_tests_properties(realtime_cpu_${suffix} PROPERTIES PROCESSORS 8 TIMEOUT 120)
    vkplay_run_test(realtime_gpu_converges_${suffix} CODE 0 ARGS --model ${model} --camera ${scene_pose} --validate
        --set renderer=2 ${settings} --set samples=2048 --screenshot ${gpu})
    set_tests_properties(realtime_gpu_converges_${suffix} PROPERTIES RUN_SERIAL ON TIMEOUT 120)
    foreach(test realtime_cpu_${suffix} realtime_gpu_converges_${suffix})
        set(file ${cpu})
        if(test MATCHES "gpu")
            set(file ${gpu})
        endif()
        add_test(NAME ${test}_${end} COMMAND reference compare ${file} ${REFERENCE_PICTURES}/${name} --allowance 0.004)
        set_tests_properties(${test} PROPERTIES FIXTURES_SETUP ${test})
        set_tests_properties(${test}_${end} PROPERTIES FIXTURES_REQUIRED ${test})
        if(ARGN)
            set_tests_properties(${test}_${end} PROPERTIES PASS_REGULAR_EXPRESSION "pictures DIFFER")
        endif()
    endforeach()
endfunction()
foreach(name ${REFERENCE_SCENES})
    realtime_converges(${name})
endforeach()
# Material colour forgotten, the same noise in every frame, the sun counted
# twice, the sky counted twice.
realtime_converges(corner 60)
realtime_converges(metals 61)
realtime_converges(floor 62)
realtime_converges(sheet 63)
# book-end: converges

# ---- The filtered picture --------------------------------------------------
# On the CPU at a sixth of the real width and height, but as fine as there
# (--fov). A limit is about a tenth above what was measured on 2026-12-22.
# realtime_cpu_view(<name> <pose> <most error> [arguments...])
function(realtime_cpu_view name pose error)
    add_test(NAME realtime_cpu_${name} COMMAND realtime_on_cpu ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf ${pose}
        --fov 11 ${REALTIME_SUN} --set exposure=1.5 --truth 256 --at-most ${error} --mean-within 0.04 ${ARGN})
    set_tests_properties(realtime_cpu_${name} PROPERTIES PROCESSORS 8 TIMEOUT 240)
endfunction()
