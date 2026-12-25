# Fire and sparks in the renderer. Included from CMakeLists.txt after rain_tests.cmake.
# particles_on_cpu tests every spark and what one sees in the flames without a GPU.
# Here: does the GPU draw the same, and is it connected correctly?
#
# A model brings them in a file beside it, so each gets a folder. The room has a fire
# before its boxes, sparks that jump off them, a fire behind the back wall that nobody may see,
# and a panel that flickers with the fire. The pond is a level mirror with a fire above it.
set(fire_room ${CMAKE_CURRENT_BINARY_DIR}/fire_room)
set(fire_pond ${CMAKE_CURRENT_BINARY_DIR}/fire_pond)
foreach(file path_scene.gltf path_scene.bin)
    configure_file(${CMAKE_SOURCE_DIR}/assets/models/${file} ${fire_room}/${file} COPYONLY)
endforeach()
configure_file(${REFERENCE_MODELS}/mirror.gltf ${fire_pond}/mirror.gltf COPYONLY)
file(GENERATE OUTPUT ${fire_room}/particles.txt CONTENT "flames 0 0.05 -1.0  0.3 0.08 0.6 0.05\nflames -0.9 0.3 -4.6  0.2 0.2 1.5 0   # behind the back wall\nsparks -0.5 0.3 -1.2  0.3 60 1.5\nsparks 1 0.5 -4.5  0.2 60 2   # there as well\nglow fire glowing panel\n")
file(GENERATE OUTPUT ${fire_pond}/particles.txt CONTENT "flames 0.1 0.3 -0.2  0 0.25 0.5 0\nsparks 0.2 0.5 -0.1  0.3 80 1\nwater 0\nwind 4 0\n")

# The same moment on the CPU and on the GPU. Without all of it (dark), with the fire of another moment (423),
# or seen through walls (424, 425) it must be another picture; and in the pond without the mirror image,
# or with one that is everywhere (426).
set(fire_view --size 320x192 --frames 6 --set particles=1 --set time=6.5)
set(fire_model_room ${fire_room}/path_scene.gltf)
set(fire_pose_room ${realtime_room_pose})
set(fire_light_room --set sun_strength=0 --set sky=0.2)
set(fire_wrong_room dark break_423 break_424 break_425 break_430 unlit)
set(fire_model_pond ${fire_pond}/mirror.gltf)
set(fire_pose_pond 0,1.2,1.6,0,-30)
set(fire_light_pond --set sun_strength=0)
set(fire_wrong_pond dark break_426 break_427)
# In a gust: rain slants and sparks are blown aside. Without it (calm), or with rain that leans against it (429).
set(fire_model_gust ${fire_model_pond})
set(fire_pose_gust 0,1.0,3.0,0,-8)
set(fire_light_gust --set sun_strength=0 --set rain=1 --set wind=1 --set time=18)
set(fire_wrong_gust calm break_429)
foreach(place room pond gust)
    foreach(way fire ${fire_wrong_${place}})
        set(settings ${fire_view} ${fire_light_${place}})
        if(way STREQUAL "dark")
            list(APPEND settings --set particles=0)
        elseif(way STREQUAL "calm")
            list(APPEND settings --set wind=0)
        elseif(way STREQUAL "unlit")            # the flames are there, but the panel stays as it is
            list(APPEND settings --set glow=1)
        elseif(way MATCHES "break_([0-9]+)")
            list(APPEND settings --set break=${CMAKE_MATCH_1})
        endif()
        add_test(NAME fire_cpu_${place}_${way} COMMAND realtime_on_cpu ${fire_model_${place}} ${fire_pose_${place}} ${settings} --out ${TEST_OUT}/fire_cpu_${place}_${way}.pfm)
        set_tests_properties(fire_cpu_${place}_${way} PROPERTIES PROCESSORS 8 TIMEOUT 400 FIXTURES_SETUP fire_cpu_${place})
    endforeach()
    foreach(way ${fire_wrong_${place}})
        set(alike --at-most 1 --mean-within 0.01)
        if(way STREQUAL "break_430")            # a flame shares its light with bounces that never find it: 0.4 % too little
            set(alike --at-most 0.3 --mean-within 0.002)
        endif()
        add_test(NAME fire_cpu_${place}_is_not_${way} COMMAND compare_light ${TEST_OUT}/fire_cpu_${place}_${way}.pfm ${TEST_OUT}/fire_cpu_${place}_fire.pfm ${alike})
        set_tests_properties(fire_cpu_${place}_is_not_${way} PROPERTIES FIXTURES_REQUIRED fire_cpu_${place} PASS_REGULAR_EXPRESSION "light WRONG")
    endforeach()
    vkplay_run_test(fire_gpu_${place} CODE 0 ARGS --model ${fire_model_${place}} --camera ${fire_pose_${place}} --validate --set renderer=2 ${fire_view}
        ${fire_light_${place}} --screenshot ${TEST_OUT}/fire_gpu_${place}.pfm)
    set_tests_properties(fire_gpu_${place} PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP fire_gpu_${place})
    # From here each pixel of the GPU looks into the flames for itself, as those of the CPU do.
    add_test(NAME fire_gpu_${place}_as_on_cpu COMMAND compare_light ${TEST_OUT}/fire_gpu_${place}.pfm ${TEST_OUT}/fire_cpu_${place}_fire.pfm --at-most 1 --mean-within 0.01)
    set_tests_properties(fire_gpu_${place}_as_on_cpu PROPERTIES FIXTURES_REQUIRED "fire_gpu_${place};fire_cpu_${place}")
endforeach()

# Four pixels share their looks into flames that are close. If they did it from afar as well (550), one would see squares.
# Close by nobody may see whether they share or not (551).
set(fire_near --model ${fire_model_room} --validate --set renderer=2 --size 1280x720 --frames 6 --set particles=1 --set sparks=0 --set time=6.5 ${fire_light_room} --camera 0,0.6,0.1,0,-15)
vkplay_run_test(fire_gpu_squares CODE 0 ARGS --model ${fire_model_room} --camera ${fire_pose_room} --set renderer=2 ${fire_view} ${fire_light_room} --set break=550 --screenshot ${TEST_OUT}/fire_gpu_squares.pfm)
vkplay_run_test(fire_gpu_near CODE 0 ARGS ${fire_near} --screenshot ${TEST_OUT}/fire_gpu_near.pfm)
vkplay_run_test(fire_gpu_near_alone CODE 0 ARGS ${fire_near} --set break=551 --screenshot ${TEST_OUT}/fire_gpu_near_alone.pfm)
set_tests_properties(fire_gpu_squares fire_gpu_near fire_gpu_near_alone PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP fire_gpu_near)
add_test(NAME fire_gpu_squares_show COMMAND compare_light ${TEST_OUT}/fire_gpu_squares.pfm ${TEST_OUT}/fire_cpu_room_fire.pfm --at-most 1 --mean-within 0.01)
add_test(NAME fire_gpu_near_as_alone COMMAND compare_light ${TEST_OUT}/fire_gpu_near.pfm ${TEST_OUT}/fire_gpu_near_alone.pfm --at-most 1 --mean-within 0.01)
set_tests_properties(fire_gpu_squares_show PROPERTIES FIXTURES_REQUIRED "fire_gpu_near;fire_cpu_room" PASS_REGULAR_EXPRESSION "light WRONG")
set_tests_properties(fire_gpu_near_as_alone PROPERTIES FIXTURES_REQUIRED fire_gpu_near)

# A clock that has run to a moment shows what a held one shows there. Switched on and off again, all of
# it leaves no trace. And with every frame sent late, nothing two frames share is overwritten.
set(fire_scene --model ${fire_room}/path_scene.gltf --validate --size 641x359 --camera ${realtime_room_pose})
vkplay_run_test(fire_gpu_never CODE 0 ARGS ${fire_scene} --frames 8 --screenshot ${TEST_OUT}/fire_gpu_never.png)
vkplay_run_test(fire_gpu_was_on CODE 0 ARGS ${fire_scene} --frames 8 --set particles=1@2 --set particles=0@6 --screenshot ${TEST_OUT}/fire_gpu_was_on.png)
add_test(NAME fire_gpu_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/fire_gpu_was_on.png ${TEST_OUT}/fire_gpu_never.png)
vkplay_run_test(fire_gpu_ran CODE 0 ARGS ${fire_scene} --frames 73 --set particles=1 --screenshot ${TEST_OUT}/fire_gpu_ran.png)
vkplay_run_test(fire_gpu_held CODE 0 ARGS ${fire_scene} --frames 2 --set particles=1 --set time=1.2 --screenshot ${TEST_OUT}/fire_gpu_held.png)
add_test(NAME fire_gpu_ran_as_held COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/fire_gpu_ran.png ${TEST_OUT}/fire_gpu_held.png)
vkplay_run_test(fire_gpu_late CODE 0 ARGS ${fire_scene} --frames 73 --set particles=1 --late --screenshot ${TEST_OUT}/fire_gpu_late.png)
add_test(NAME fire_gpu_late_as_ran COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/fire_gpu_late.png ${TEST_OUT}/fire_gpu_ran.png)
set_tests_properties(fire_gpu_never fire_gpu_was_on fire_gpu_ran fire_gpu_held fire_gpu_late PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP fire_gpu_moments)
set_tests_properties(fire_gpu_leaves_no_trace fire_gpu_ran_as_held fire_gpu_late_as_ran PROPERTIES FIXTURES_REQUIRED fire_gpu_moments)

# The exact mean of paths (rt_sum) knows one moment only: while the fire burns it begins again in every frame, as the reference does.
# So its last picture is about as bright as many frames of that moment, and not as the mean of a second in which the fire flickers.
set(fire_mean --model ${fire_room}/path_scene.gltf --validate --size 320x192 --camera ${realtime_room_pose} --set renderer=2 --set rt_sum=1 --set particles=1 --set sun_strength=0 --set sky=0)
vkplay_run_test(fire_gpu_mean_ran CODE 0 ARGS ${fire_mean} --set samples=64 --screenshot ${TEST_OUT}/fire_gpu_mean_ran.pfm)
vkplay_run_test(fire_gpu_mean_held CODE 0 ARGS ${fire_mean} --set samples=64 --set time=1.05 --screenshot ${TEST_OUT}/fire_gpu_mean_held.pfm)
set_tests_properties(fire_gpu_mean_ran fire_gpu_mean_held PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP fire_gpu_mean)
add_test(NAME fire_gpu_mean_of_one_moment COMMAND compare_light ${TEST_OUT}/fire_gpu_mean_ran.pfm ${TEST_OUT}/fire_gpu_mean_held.pfm --at-most 100 --mean-within 0.01)
set_tests_properties(fire_gpu_mean_of_one_moment PROPERTIES FIXTURES_REQUIRED fire_gpu_mean)

# A high fire behind the red sphere, whose edge cuts through the flames. What stands before them is known for one pixel in
# four only, as at quality=3 (coarse), and they must end at the same places all the same: where those pixels disagree, rays
# are asked. 432: nobody asks.
set(fire_behind ${CMAKE_CURRENT_BINARY_DIR}/fire_behind)
foreach(file path_scene.gltf path_scene.bin)
    configure_file(${CMAKE_SOURCE_DIR}/assets/models/${file} ${fire_behind}/${file} COPYONLY)
endforeach()
file(GENERATE OUTPUT ${fire_behind}/particles.txt CONTENT "flames 0.8 0.05 -2.3  0.55 0.15 0.9 0\n")
foreach(way fine coarse break_432)
    set(settings ${fire_view} ${fire_light_room})
    if(NOT way STREQUAL "fine")
        list(APPEND settings --set fire_coarse=1)
    endif()
    if(way STREQUAL "break_432")
        list(APPEND settings --set break=432)
    endif()
    add_test(NAME fire_cpu_behind_${way} COMMAND realtime_on_cpu ${fire_behind}/path_scene.gltf 0.8,0.8,0.2,0,-8 ${settings} --out ${TEST_OUT}/fire_cpu_behind_${way}.pfm)
    set_tests_properties(fire_cpu_behind_${way} PROPERTIES PROCESSORS 8 TIMEOUT 400 FIXTURES_SETUP fire_cpu_behind)
    if(NOT way STREQUAL "fine")
        add_test(NAME fire_cpu_edges_${way} COMMAND compare_light ${TEST_OUT}/fire_cpu_behind_${way}.pfm ${TEST_OUT}/fire_cpu_behind_fine.pfm --at-most 1.3 --mean-within 0.01)
        set_tests_properties(fire_cpu_edges_${way} PROPERTIES FIXTURES_REQUIRED fire_cpu_behind)
    endif()
endforeach()
set_tests_properties(fire_cpu_edges_break_432 PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# At dusk the hour brings an exposure of its own, and flames are filmed with it (434: they are not told). The two are
# alike in all but the flames, so if nobody told them, this picture and the wrong one would be the same, bit for bit (they are 0.5 steps of 255 apart).
foreach(way right break_434)
    set(settings ${fire_view} --set time_of_day=18.6)
    if(way STREQUAL "break_434")
        list(APPEND settings --set break=434)
    endif()
    vkplay_run_test(fire_gpu_dusk_${way} CODE 0 ARGS --model ${fire_model_room} --camera ${fire_pose_room} --validate --set renderer=2 ${settings}
        --screenshot ${TEST_OUT}/fire_gpu_dusk_${way}.pfm)
    set_tests_properties(fire_gpu_dusk_${way} PROPERTIES RUN_SERIAL ON TIMEOUT 120 FIXTURES_SETUP fire_gpu_dusk)
endforeach()
add_test(NAME fire_gpu_dusk_is_not_break_434 COMMAND compare_light ${TEST_OUT}/fire_gpu_dusk_break_434.pfm ${TEST_OUT}/fire_gpu_dusk_right.pfm --at-most 0.2 --mean-within 0.002)
set_tests_properties(fire_gpu_dusk_is_not_break_434 PROPERTIES FIXTURES_REQUIRED fire_gpu_dusk PASS_REGULAR_EXPRESSION "light WRONG")
