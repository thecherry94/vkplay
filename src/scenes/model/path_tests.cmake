# The path tracer, judged by check_path.cpp. Included from CMakeLists.txt.
#
# Most pictures are made twice: by path_on_cpu (tests path_cpu_*), which runs
# the same shader without a GPU, and by the renderer (tests path_gpu_*). All
# are small: at most 320x180, one sample per pixel and frame.
set(PATH_ROOM "path_scene;0,1.5,3.5,0,0")       # looking into the open room
set(PATH_OBJECTS "test_scene;0,1.5,7,0,0")      # every kind of material
set(PATH_NEAR "shadow_scene;-130.4,6.4,-100.3,45,-40")   # the tilted plane, far from the origin
set(PATH_WIDE "shadow_scene;-5,4,-6,-139.4,-20.8")

function(path_file out device name)
    set(${out} ${TEST_OUT}/path_${device}_${name}.png PARENT_SCOPE)
endfunction()

# path_picture(<name> <place> <devices> <width>x<height> [name=value ...])
function(path_picture name place devices size)
    list(GET ${place} 0 model)
    list(GET ${place} 1 camera)
    set(model ${CMAKE_SOURCE_DIR}/assets/models/${model}.gltf)
    set(settings "")
    foreach(setting ${ARGN})
        list(APPEND settings --set ${setting})
    endforeach()
    foreach(device ${devices})
        path_file(file ${device} ${name})
        if(device STREQUAL "cpu")
            add_test(NAME path_cpu_${name} COMMAND path_on_cpu ${model} ${camera} ${file} --size ${size} ${settings})
            set_tests_properties(path_cpu_${name} PROPERTIES PASS_REGULAR_EXPRESSION " 0 paths dropped.*wrote" TIMEOUT 180)
        else()
            vkplay_run_test(path_gpu_${name} CODE 0 REGEX "samples per pixel, 0 paths dropped, 0 rays cut off"
                ARGS --model ${model} --validate --camera ${camera} --size ${size} --set renderer=1 --set tonemapper=2
                     ${settings} --screenshot ${file})
        endif()
        set_tests_properties(path_${device}_${name} PROPERTIES FIXTURES_SETUP path_${device}_${name})
    endforeach()
endfunction()

# path_judge(<test> <verdict: ok or WRONG> <mode> <picture or number>...)
# Pictures are named <device>:<name>.
function(path_judge test verdict mode)
    set(arguments "")
    set(needed "")
    foreach(argument ${ARGN})
        if(argument MATCHES "^(cpu|gpu):(.+)$")
            path_file(file ${CMAKE_MATCH_1} ${CMAKE_MATCH_2})
            list(APPEND arguments ${file})
            list(APPEND needed path_${CMAKE_MATCH_1}_${CMAKE_MATCH_2})
        else()
            list(APPEND arguments ${argument})
        endif()
    endforeach()
    add_test(NAME ${test} COMMAND check_path ${mode} ${arguments})
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED "${needed}" PASS_REGULAR_EXPRESSION "pictures ${verdict}")
endfunction()

# book-begin: tests
# The furnace: white metal in uniform light vanishes. 0.50289 is stored as 188.
path_picture(furnace PATH_OBJECTS "cpu;gpu" 160x96 furnace=1 sky=0.50289 samples=64)
# The room: 64 samples with two seeds, 16 samples with two others.
set(room bounces=16 exposure=-1)
path_picture(room_a PATH_ROOM "cpu;gpu" 160x96 ${room} samples=64 seed=1)
path_picture(room_b PATH_ROOM "cpu;gpu" 160x96 ${room} samples=64 seed=2)
path_picture(room_few_a PATH_ROOM "cpu;gpu" 160x96 ${room} samples=16 seed=3)
path_picture(room_few_b PATH_ROOM "cpu;gpu" 160x96 ${room} samples=16 seed=4)
path_picture(objects PATH_OBJECTS "cpu;gpu" 160x96 exposure=-1 samples=64)
foreach(device cpu gpu)
    path_judge(path_${device}_furnace_vanishes ok furnace ${device}:furnace 0.50289)
    path_judge(path_${device}_seeds_agree ok same ${device}:room_a ${device}:room_b)
    path_judge(path_${device}_noise_falls ok noise ${device}:room_few_a ${device}:room_few_b ${device}:room_a ${device}:room_b 4)
endforeach()
# The GPU's rays, textures and arithmetic against the CPU's.
path_judge(path_gpu_room_as_on_cpu ok same gpu:room_a cpu:room_b)
path_judge(path_gpu_objects_as_on_cpu ok same gpu:objects cpu:objects)

# Deliberate mistakes (numbers: pathtrace.slang), each with the picture that
# shows it: no cosine, wrong pdf, no weights; roulette without repayment,
# bounces without colour.
foreach(mistake 20 21 22)
    path_picture(break_${mistake} PATH_OBJECTS "cpu;gpu" 160x96 furnace=1 sky=0.50289 samples=64 break=${mistake})
    foreach(device cpu gpu)
        path_judge(path_${device}_break_${mistake}_is_caught WRONG furnace ${device}:break_${mistake} 0.50289)
    endforeach()
endforeach()
foreach(mistake 23 25)
    path_picture(break_${mistake} PATH_ROOM "cpu;gpu" 160x96 ${room} samples=64 seed=2 break=${mistake})
    foreach(device cpu gpu)
        path_judge(path_${device}_break_${mistake}_is_caught WRONG same ${device}:room_a ${device}:break_${mistake})
    endforeach()
endforeach()

# One bounce, no sky: what the G-buffer renderer shows with its shadows. One
# sample is enough, because nothing is left to chance but the place in the
# pixel. On the tilted plane far from the origin nothing may differ.
set(direct bounces=1 sky=0 exposure=-1 samples=1)
foreach(case "objects;PATH_OBJECTS;0.3" "wide;PATH_WIDE;0.3" "room;PATH_ROOM;0.3" "near;PATH_NEAR;0.01")
    list(GET case 0 name)
    list(GET case 1 place)
    list(GET case 2 allowed)
    path_picture(direct_${name} ${place} gpu 320x180 ${direct})
    list(GET ${place} 0 model)
    list(GET ${place} 1 camera)
    path_file(file gpu raster_${name})
    vkplay_run_test(path_gpu_raster_${name} CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/${model}.gltf --validate
        --camera ${camera} --size 320x180 --set tonemapper=2 --set sky=0 --set exposure=-1 --screenshot ${file})
    set_tests_properties(path_gpu_raster_${name} PROPERTIES FIXTURES_SETUP path_gpu_raster_${name})
    path_judge(path_gpu_direct_${name}_as_raster ok raster gpu:direct_${name} gpu:raster_${name} --allowed ${allowed})
endforeach()
# The sun counted twice; rays that start exactly on the surface.
path_picture(break_24 PATH_ROOM gpu 320x180 ${direct} break=24)
path_judge(path_gpu_break_24_is_caught WRONG raster gpu:break_24 gpu:raster_room --allowed 0.3)
path_picture(break_26 PATH_NEAR gpu 320x180 ${direct} break=26)
path_judge(path_gpu_break_26_is_caught WRONG raster gpu:break_26 gpu:raster_near --allowed 0.01)
# book-end: tests

# The same seed gives the same picture, bit for bit.
path_picture(room_again PATH_ROOM gpu 160x96 ${room} samples=16 seed=3)
path_file(first gpu room_few_a)
path_file(second gpu room_again)
add_test(NAME path_gpu_same_seed_same_picture COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
set_tests_properties(path_gpu_same_seed_same_picture PROPERTIES FIXTURES_REQUIRED "path_gpu_room_few_a;path_gpu_room_again")
# As many frames as samples were asked for.
vkplay_run_test(path_gpu_samples_decide CODE 0 REGEX "rendering 5 frame.*path tracer: 5 samples per pixel"
    ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --validate --size 64x64 --set renderer=1 --set samples=5
         --screenshot ${TEST_OUT}/path_gpu_five.png)

# For Ray Reconstruction each path goes through the centre of its pixel. With
# nothing but glowing surfaces there is then no chance left in the picture:
# two seeds, one picture. Not so when paths go anywhere within the pixel.
set(glow bounces=1 samples=1 sun_strength=0 sky=0)
foreach(centred 0 1)
    foreach(seed 0 1)
        path_picture(centred_${centred}_${seed} PATH_ROOM cpu 160x90 ${glow} centred=${centred} seed=${seed})
    endforeach()
    path_file(first cpu centred_${centred}_0)
    path_file(second cpu centred_${centred}_1)
    add_test(NAME path_cpu_centred_${centred}_two_seeds COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
    set_tests_properties(path_cpu_centred_${centred}_two_seeds PROPERTIES
        FIXTURES_REQUIRED "path_cpu_centred_${centred}_0;path_cpu_centred_${centred}_1")
endforeach()
set_tests_properties(path_cpu_centred_0_two_seeds PROPERTIES PASS_REGULAR_EXPRESSION "differ")
