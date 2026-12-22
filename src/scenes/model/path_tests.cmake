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
foreach(rays 0 15)     # the reference and a fast variant (below)
    foreach(centred 0 1)
        set(name centred_${centred}_rays_${rays})
        foreach(seed 0 1)
            path_picture(${name}_${seed} PATH_ROOM cpu 160x90 ${glow} centred=${centred} seed=${seed} rays=${rays})
        endforeach()
        path_file(first cpu ${name}_0)
        path_file(second cpu ${name}_1)
        add_test(NAME path_cpu_${name}_two_seeds COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
        set_tests_properties(path_cpu_${name}_two_seeds PROPERTIES FIXTURES_REQUIRED "path_cpu_${name}_0;path_cpu_${name}_1")
    endforeach()
    set_tests_properties(path_cpu_centred_0_rays_${rays}_two_seeds PROPERTIES WILL_FAIL ON)
endforeach()

# ---- The fast variants (--set rays=N, PathFeature in base/pathtracer.h) ------
# Other random numbers than the reference, the same light. Nothing here goes
# to a GPU before the CPU has checked what the GPU will follow blindly.
# Labels, in the order in which to try them on a GPU for the first time:
#   ctest -j1 -L fast_1_compute     as the reference, with other arithmetic
#   ctest -j1 -L fast_2_structures  other acceleration structures, micromaps
#   ctest -j1 -L fast_3_pipeline    ray tracing pipelines
function(fast_label label)
    foreach(name ${ARGN})
        if(TEST path_gpu_${name})
            set_tests_properties(path_gpu_${name} PROPERTIES LABELS ${label})
        endif()
    endforeach()
endfunction()

# book-begin: fast-tests
# fast_variant(<rays> <devices> <label>)
function(fast_variant rays devices label)
    path_picture(fast_${rays}_room PATH_ROOM "${devices}" 160x96 ${room} samples=64 seed=5 rays=${rays})
    path_picture(fast_${rays}_objects PATH_OBJECTS "${devices}" 160x96 exposure=-1 samples=64 seed=5 rays=${rays})
    path_picture(fast_${rays}_furnace PATH_OBJECTS "${devices}" 160x96 furnace=1 sky=0.50289 samples=64 rays=${rays})
    foreach(device ${devices})
        path_judge(path_${device}_fast_${rays}_room_as_reference ok same ${device}:room_a ${device}:fast_${rays}_room)
        path_judge(path_${device}_fast_${rays}_objects_as_reference ok same ${device}:objects ${device}:fast_${rays}_objects)
        path_judge(path_${device}_fast_${rays}_furnace_vanishes ok furnace ${device}:fast_${rays}_furnace 0.50289)
    endforeach()
    if("gpu" IN_LIST devices)
        set(names fast_${rays}_room fast_${rays}_objects fast_${rays}_furnace)
        foreach(name ${names})
            set_tests_properties(path_gpu_${name} PROPERTIES FIXTURES_REQUIRED "fast_rays;accel_plan")
        endforeach()
        fast_label(${label} ${names} fast_${rays}_room_as_reference fast_${rays}_objects_as_reference fast_${rays}_furnace_vanishes)
    endif()
endfunction()
foreach(rays 15 31 47 79 127)
    fast_variant(${rays} "cpu;gpu" fast_1_compute)
endforeach()
foreach(rays 512 1024 2048 1551)        # micromaps, merged, parts alone; 1024 + 512 + 15
    fast_variant(${rays} gpu fast_2_structures)
endforeach()
foreach(rays 137 393 511)               # pipeline; sorted; everything
    fast_variant(${rays} gpu fast_3_pipeline)
endforeach()

# The deliberate mistakes must be noticed here too.
foreach(mistake 20 21 22)
    path_picture(fast_break_${mistake} PATH_OBJECTS "cpu;gpu" 160x96 furnace=1 sky=0.50289 samples=64 rays=127 break=${mistake})
    path_judge(path_cpu_fast_break_${mistake}_is_caught WRONG furnace cpu:fast_break_${mistake} 0.50289)
    path_judge(path_gpu_fast_break_${mistake}_is_caught WRONG furnace gpu:fast_break_${mistake} 0.50289)
    fast_label(fast_1_compute fast_break_${mistake} fast_break_${mistake}_is_caught)
endforeach()
foreach(mistake 23 24 25)
    path_picture(fast_break_${mistake} PATH_ROOM "cpu;gpu" 160x96 ${room} samples=64 seed=5 rays=127 break=${mistake})
    path_judge(path_cpu_fast_break_${mistake}_is_caught WRONG same cpu:room_a cpu:fast_break_${mistake})
    path_judge(path_gpu_fast_break_${mistake}_is_caught WRONG same gpu:room_a gpu:fast_break_${mistake})
    fast_label(fast_1_compute fast_break_${mistake} fast_break_${mistake}_is_caught)
endforeach()
# book-end: fast-tests

# Camera rays find what the rasterizer draws, holes and one-sided parts
# included, whoever decides about the holes.
foreach(pair "15;fast_1_compute" "512;fast_2_structures" "527;fast_2_structures" "511;fast_3_pipeline" "1023;fast_3_pipeline")
    list(GET pair 0 rays)
    list(GET pair 1 label)
    foreach(case "objects;PATH_OBJECTS;0.3" "near;PATH_NEAR;0.01")
        list(GET case 0 name)
        list(GET case 1 place)
        list(GET case 2 allowed)
        path_picture(fast_${rays}_direct_${name} ${place} gpu 320x180 ${direct} rays=${rays})
        path_judge(path_gpu_fast_${rays}_direct_${name}_as_raster ok raster gpu:fast_${rays}_direct_${name} gpu:raster_${name} --allowed ${allowed})
        fast_label(${label} fast_${rays}_direct_${name} fast_${rays}_direct_${name}_as_raster)
    endforeach()
endforeach()
