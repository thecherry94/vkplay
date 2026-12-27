# Things that come and go while the scene runs (base/comings.h), told by a script (--things, things_script.h). Included from CMakeLists.txt.
#
# At the end the same things stand at the same places, once since the first frame, once after much coming and going: the last picture has to be the same, bit for bit, though everything
# has other numbers. Without a filter no frame depends on earlier ones. In the wind, so that what sways has to lean as well, and on foot of the clock: both are at the same second.
set(things_model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_moving.gltf)
set(things_scripts ${CMAKE_SOURCE_DIR}/tests/things)
set(things_view --camera 0.15,1.62,4,0,-12 --size 320x180 --validate --set upscaler=0 --set wind=1)
set(things_lane --model ${things_model} ${things_view} --frames 48)
set(things_ways "raster --set renderer=0 --set view_rays=0" "rays --set renderer=0 --set view_rays=1" "paths --set renderer=2 --set denoise=0")
foreach(way ${things_ways} "reference --set renderer=1 --set time=0.5 --set samples=2")
    separate_arguments(way)
    list(POP_FRONT way name)
    foreach(script from_the_start come_and_go)
        vkplay_run_test(things_gpu_${name}_${script} CODE 0 REGEX "things came" ARGS ${things_lane} ${way} --things ${things_scripts}/${script}.txt --screenshot ${TEST_OUT}/things_${name}_${script}.png)
    endforeach()
    vkplay_run_test(things_gpu_${name}_none CODE 0 WITHOUT "room for" ARGS ${things_lane} ${way} --screenshot ${TEST_OUT}/things_${name}_none.png)
    set_tests_properties(things_gpu_${name}_from_the_start things_gpu_${name}_come_and_go things_gpu_${name}_none PROPERTIES FIXTURES_SETUP things_${name} TIMEOUT 240)
    add_test(NAME things_gpu_${name}_same COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/things_${name}_from_the_start.png ${TEST_OUT}/things_${name}_come_and_go.png)
    add_test(NAME things_gpu_${name}_seen COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/things_${name}_from_the_start.png ${TEST_OUT}/things_${name}_none.png)
    set_tests_properties(things_gpu_${name}_same things_gpu_${name}_seen PROPERTIES FIXTURES_REQUIRED things_${name})
    set_tests_properties(things_gpu_${name}_seen PROPERTIES WILL_FAIL ON)
endforeach()
# 855: only every other frame knows what has changed.
vkplay_run_test(things_gpu_break_855 CODE 0 ARGS ${things_lane} --set renderer=0 --set view_rays=1 --set break=855 --things ${things_scripts}/come_and_go.txt --screenshot ${TEST_OUT}/things_break_855.png)
set_tests_properties(things_gpu_break_855 PROPERTIES FIXTURES_SETUP things_rays TIMEOUT 240)
add_test(NAME things_gpu_break_855_is_caught COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/things_rays_from_the_start.png ${TEST_OUT}/things_break_855.png)
set_tests_properties(things_gpu_break_855_is_caught PROPERTIES FIXTURES_REQUIRED things_rays WILL_FAIL ON)

# When a top level is built and not only refitted: not for a few, and for masses once in each frame slot.
foreach(case few:0 masses:2)
    string(REPLACE ":" ";" case ${case})
    list(POP_FRONT case name builds)
    vkplay_run_test(things_gpu_${name} CODE 0 REGEX "; ${builds} top levels were built anew" ARGS --model ${things_model} ${things_view} --frames 70 --set renderer=0 --set view_rays=1 --things ${things_scripts}/${name}.txt --screenshot ${TEST_OUT}/things_${name}.png)
    set_tests_properties(things_gpu_${name} PROPERTIES TIMEOUT 240)
endforeach()

# Both of those scripts take the same way, so a mistake that everybody makes who comes would be in both pictures. Therefore once more against scenes that have the same things in their file, as
# ordinary objects. What the file knows and a thing that comes does not is left out: the dirt along its foot (age), and triangles that lie in the world already (share_triangles).
find_package(Python3 3.9 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    function(things_against_the_file name script model)     # further arguments: the view and the way of drawing
        set(own ${TEST_OUT}/things_file_${name})
        add_test(NAME things_gpu_file_${name}_written COMMAND ${Python3_EXECUTABLE} -B ${things_scripts}/into_the_file.py ${model} ${things_scripts}/${script}.txt ${own}/scene.gltf)
        set_tests_properties(things_gpu_file_${name}_written PROPERTIES FIXTURES_SETUP things_file_written_${name})
        set(both --validate --frames 6 --set upscaler=0 --set age=0 --set share_triangles=2 ${ARGN})
        vkplay_run_test(things_gpu_file_${name}_script CODE 0 REGEX "things came" ARGS --model ${model} ${both} --things ${things_scripts}/${script}.txt --screenshot ${own}/script.png)
        vkplay_run_test(things_gpu_file_${name}_file CODE 0 WITHOUT "room for" ARGS --model ${own}/scene.gltf ${both} --screenshot ${own}/file.png)
        set_tests_properties(things_gpu_file_${name}_script things_gpu_file_${name}_file PROPERTIES FIXTURES_REQUIRED things_file_written_${name} FIXTURES_SETUP things_file_${name} TIMEOUT 240)
        add_test(NAME things_gpu_file_${name}_same COMMAND ${CMAKE_COMMAND} -E compare_files ${own}/script.png ${own}/file.png)
        set_tests_properties(things_gpu_file_${name}_same PROPERTIES FIXTURES_REQUIRED things_file_${name})
    endfunction()
    foreach(way ${things_ways})
        separate_arguments(way)
        list(POP_FRONT way name)
        things_against_the_file(${name} like_the_file ${things_model} --camera 0.15,1.62,4,0,-22 --size 320x180 --set wind=1 ${way})
    endforeach()
    # The sun in black and white on a pillar two centimetres thick.
    things_against_the_file(small small_pillar ${CMAKE_SOURCE_DIR}/assets/models/reference/round.gltf --camera -0.75,1.24,0.64,0,-12 --size 480x480 --set renderer=0 --set view=7 --set sun_size=0 --set tonemapper=2)
endif()
