# Things that come and go while the scene runs (base/comings.h), told by a script (--things, things_script.h). Included from CMakeLists.txt.
#
# At the end the same things stand at the same places, once since the first frame, once after much coming and going: the last picture has to be the same, bit for bit, though everything
# has other numbers. Without a filter no frame depends on earlier ones. In the wind, so that what sways has to lean as well, and on foot of the clock: both are at the same second.
set(things_lane --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_moving.gltf --camera 0.15,1.62,4,0,-12 --size 320x180 --validate --frames 48 --set upscaler=0 --set wind=1)
foreach(way "raster --set renderer=0 --set view_rays=0" "rays --set renderer=0 --set view_rays=1" "paths --set renderer=2 --set denoise=0" "reference --set renderer=1 --set time=0.5 --set samples=2")
    separate_arguments(way)
    list(POP_FRONT way name)
    foreach(script from_the_start come_and_go)
        vkplay_run_test(things_gpu_${name}_${script} CODE 0 REGEX "things came" ARGS ${things_lane} ${way} --things ${CMAKE_SOURCE_DIR}/tests/things/${script}.txt --screenshot ${TEST_OUT}/things_${name}_${script}.png)
    endforeach()
    vkplay_run_test(things_gpu_${name}_none CODE 0 WITHOUT "room for" ARGS ${things_lane} ${way} --screenshot ${TEST_OUT}/things_${name}_none.png)
    set_tests_properties(things_gpu_${name}_from_the_start things_gpu_${name}_come_and_go things_gpu_${name}_none PROPERTIES FIXTURES_SETUP things_${name} TIMEOUT 240)
    add_test(NAME things_gpu_${name}_same COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/things_${name}_from_the_start.png ${TEST_OUT}/things_${name}_come_and_go.png)
    add_test(NAME things_gpu_${name}_seen COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/things_${name}_from_the_start.png ${TEST_OUT}/things_${name}_none.png)
    set_tests_properties(things_gpu_${name}_same things_gpu_${name}_seen PROPERTIES FIXTURES_REQUIRED things_${name})
    set_tests_properties(things_gpu_${name}_seen PROPERTIES WILL_FAIL ON)
endforeach()
# 855: only every other frame knows what has changed.
vkplay_run_test(things_gpu_break_855 CODE 0 ARGS ${things_lane} --set renderer=0 --set view_rays=1 --set break=855 --things ${CMAKE_SOURCE_DIR}/tests/things/come_and_go.txt --screenshot ${TEST_OUT}/things_break_855.png)
set_tests_properties(things_gpu_break_855 PROPERTIES FIXTURES_SETUP things_rays TIMEOUT 240)
add_test(NAME things_gpu_break_855_is_caught COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/things_rays_from_the_start.png ${TEST_OUT}/things_break_855.png)
set_tests_properties(things_gpu_break_855_is_caught PROPERTIES FIXTURES_REQUIRED things_rays WILL_FAIL ON)
