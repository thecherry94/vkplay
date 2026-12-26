# Steam in the renderer. Included from CMakeLists.txt after fog_tests.cmake.
# steam_on_cpu tests the shaders without a GPU, against sums in small steps.
# Here: does the GPU draw the same steam, and is it connected correctly?
#
# A model brings its plumes in a file beside it, so the room gets a folder.
set(steam_room ${CMAKE_CURRENT_BINARY_DIR}/steam_room)
foreach(file path_scene.gltf path_scene.bin)
    configure_file(${CMAKE_SOURCE_DIR}/assets/models/${file} ${steam_room}/${file} COPYONLY)
endforeach()
file(GENERATE OUTPUT ${steam_room}/steam.txt CONTENT "0 0.4 0.8  0.2 1.6 30 0.5   # in the middle, thick, for steam as close as this is thinned\n0.7 0.2 1.6  0.12 1.2 45 0.4\n0 0.3 -6.5  0.5 2.5 8 0.5   # behind the back wall: nobody may see it\n")

# The same frames of a moving camera, on the CPU and on the GPU: in fog; by the
# light of the room's lamp alone, without fog; and with a clock that runs,
# although nothing else in the room moves (runs). Without steam (dry), seen
# through walls (151), or not rising (153) it must be another picture.
set(steam_view --size 320x192 --frames 12 --path move:0.02,0,0 --set steam=1)
set(steam_light_fog --set sun_size=0.53 --set fog=0.1 --set fog_height=3 --set time=3.3)
set(steam_light_lamp --set sun_strength=0 --set sky=0 --set time=3.3)
set(steam_light_runs --set sun_size=0.53 --set animate=20)
set(steam_wrong_fog dry break_153)
set(steam_wrong_lamp dry break_151)
set(steam_wrong_runs break_153)
foreach(light fog lamp runs)
    foreach(way steam ${steam_wrong_${light}})
        set(settings ${steam_view} ${steam_light_${light}})
        if(way STREQUAL "dry")
            list(APPEND settings --set steam=0)
        elseif(way MATCHES "break_([0-9]+)")
            list(APPEND settings --set break=${CMAKE_MATCH_1})
        endif()
        add_test(NAME steam_cpu_${light}_${way} COMMAND realtime_on_cpu ${steam_room}/path_scene.gltf ${realtime_room_pose} ${settings}
            --out ${TEST_OUT}/steam_cpu_${light}_${way}.pfm)
        set_tests_properties(steam_cpu_${light}_${way} PROPERTIES PROCESSORS 8 TIMEOUT 400 FIXTURES_SETUP steam_cpu_${light})
    endforeach()
    foreach(way ${steam_wrong_${light}})
        add_test(NAME steam_cpu_${light}_is_not_${way} COMMAND compare_light ${TEST_OUT}/steam_cpu_${light}_${way}.pfm ${TEST_OUT}/steam_cpu_${light}_steam.pfm
            --at-most 1 --mean-within 0.01)
        set_tests_properties(steam_cpu_${light}_is_not_${way} PROPERTIES FIXTURES_REQUIRED steam_cpu_${light} PASS_REGULAR_EXPRESSION "light WRONG")
    endforeach()
    vkplay_run_test(steam_gpu_${light} CODE 0 ARGS --model ${steam_room}/path_scene.gltf --camera ${realtime_room_pose} --validate --set renderer=2 ${steam_view}
        ${steam_light_${light}} --screenshot ${TEST_OUT}/steam_gpu_${light}.pfm)
    set_tests_properties(steam_gpu_${light} PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP steam_gpu_${light})
    add_test(NAME steam_gpu_${light}_as_on_cpu COMMAND compare_light ${TEST_OUT}/steam_gpu_${light}.pfm ${TEST_OUT}/steam_cpu_${light}_steam.pfm
        --at-most 1.5 --mean-within 0.01)
    set_tests_properties(steam_gpu_${light}_as_on_cpu PROPERTIES FIXTURES_REQUIRED "steam_gpu_${light};steam_cpu_${light}")
endforeach()

# Switched on and off again it leaves no trace, and after a cut it is that of a
# fresh start, bit for bit.
set(steam_scene --model ${steam_room}/path_scene.gltf --validate --size 641x359 --set time=3.3)
vkplay_run_test(steam_gpu_never CODE 0 ARGS ${steam_scene} --camera ${realtime_room_pose} --frames 8 --screenshot ${TEST_OUT}/steam_gpu_never.png)
vkplay_run_test(steam_gpu_was_on CODE 0 ARGS ${steam_scene} --camera ${realtime_room_pose} --frames 8 --set steam=1@2 --set steam=0@6
    --screenshot ${TEST_OUT}/steam_gpu_was_on.png)
add_test(NAME steam_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/steam_gpu_was_on.png ${TEST_OUT}/steam_gpu_never.png)
set_tests_properties(steam_gpu_never steam_gpu_was_on PROPERTIES FIXTURES_SETUP steam_gpu_trace)
set_tests_properties(steam_gpu_leaves_no_trace PROPERTIES FIXTURES_REQUIRED steam_gpu_trace)
vkplay_run_test(steam_gpu_fresh CODE 0 ARGS ${steam_scene} --camera 0,1.5,3.5,0,0 --frames 1 --set steam=1 --screenshot ${TEST_OUT}/steam_gpu_fresh.png)
vkplay_run_test(steam_gpu_cut CODE 0 ARGS ${steam_scene} --camera 0,1.5,3.5,10,0 --path cut:7,0,1.5,3.5,0,0 --frames 8 --set steam=1
    --screenshot ${TEST_OUT}/steam_gpu_cut.png)
add_test(NAME steam_gpu_cut_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/steam_gpu_cut.png ${TEST_OUT}/steam_gpu_fresh.png)
set_tests_properties(steam_gpu_cut steam_gpu_fresh PROPERTIES FIXTURES_SETUP steam_gpu_cut)
set_tests_properties(steam_gpu_cut_content PROPERTIES FIXTURES_REQUIRED steam_gpu_cut)

# In the lane, with everything on, before an upscaler and through every resize.
vkplay_run_test(steam_gpu_selftest CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_moving.gltf --validate --selftest
    --environment ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_sky.hdr --set renderer=2 --set upscaler=1 --set scale=0.6 --set steam=1 --set fog=0.03)
set_tests_properties(steam_gpu_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 180)

# From so far away that a plume is narrower than 2.5 pixels nobody looks for its light, and nobody draws it: there are no such passes. Close by there are.
set(steam_passes --model ${steam_room}/path_scene.gltf --size 320x192 --frames 30 --set renderer=2 --set steam=1)
vkplay_run_test(steam_gpu_sleeps CODE 0 REGEX "  paths  " WITHOUT "  steam light  |  steam   " ARGS ${steam_passes} --camera 0,1.5,1600,0,0 --benchmark ${TEST_OUT}/steam_gpu_sleeps.json)
vkplay_run_test(steam_gpu_is_awake CODE 0 REGEX "  steam light  .*  steam   " ARGS ${steam_passes} --camera 0,1.5,3.5,0,0 --benchmark ${TEST_OUT}/steam_gpu_is_awake.json)
