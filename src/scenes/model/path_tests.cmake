# The path tracer, judged by check_path.cpp. Included from CMakeLists.txt.
#
# Most pictures are made twice: by path_on_cpu (tests path_cpu_*), which runs
# the same shader without a GPU, and by the renderer (tests path_gpu_*). All
# are small: at most 320x180, one sample per pixel and frame.
set(PATH_ROOM "path_scene;0,1.5,3.5,0,0")       # looking into the open room
set(PATH_OBJECTS "test_scene;0,1.5,7,0,0")      # every kind of material
set(PATH_NEAR "shadow_scene;-130.4,6.4,-100.3,45,-40")   # the tilted plane, far from the origin
set(PATH_WIDE "shadow_scene;-5,4,-6,-139.4,-20.8")
set(PATH_RELIEF "reference/relief;0,1.3,2.6,0,-14")      # normal maps on stretched and mirrored objects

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
            set_tests_properties(path_cpu_${name} PROPERTIES PASS_REGULAR_EXPRESSION " 0 paths dropped, 0 rays cut off.*wrote" TIMEOUT 180)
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

# Pictures that need not be the same but close, like those of a network that
# removes noise (taa_tests.cmake, which uses the same limits). Not close enough:
# bounces without colour, and nothing at all.
set(NEAR_LIMITS 3 10 35)
path_picture(black PATH_ROOM cpu 160x96 bounces=1 samples=1 exposure=-30)
path_judge(path_cpu_near ok near cpu:room_few_a cpu:room_b ${NEAR_LIMITS})
path_judge(path_cpu_near_not_25 WRONG near cpu:break_25 cpu:room_b ${NEAR_LIMITS})
path_judge(path_cpu_near_not_black WRONG near cpu:black cpu:room_b ${NEAR_LIMITS})
path_judge(path_cpu_near_needs_light WRONG near cpu:black cpu:black ${NEAR_LIMITS})

# One bounce, no sky, no lamps: what the G-buffer renderer shows with its shadows. One
# sample is enough, because nothing is left to chance but the place in the
# pixel. On the tilted plane far from the origin nothing may differ. (The
# limit of `relief` is a guess, still to be confirmed on a GPU.)
set(direct bounces=1 sky=0 lights=0 exposure=-1 samples=1)
foreach(case "objects;PATH_OBJECTS;0.3" "wide;PATH_WIDE;0.3" "room;PATH_ROOM;0.3" "near;PATH_NEAR;0.01" "relief;PATH_RELIEF;0.3")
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
# From behind, with the sun on that side: what has one side only is not there, for rays as for the rasterizer.
# 517: the acceleration structures take everything for two-sided.
set(PATH_BEHIND "test_scene;0,1.5,-7,180,0")
set(behind bounces=1 sky=0 lights=0 exposure=-1 samples=1 sun_azimuth=-132.5)
path_picture(direct_behind PATH_BEHIND gpu 320x180 ${behind})
path_file(file gpu raster_behind)
vkplay_run_test(path_gpu_raster_behind CODE 0 ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/test_scene.gltf --validate --camera 0,1.5,-7,180,0
    --size 320x180 --set tonemapper=2 --set sky=0 --set exposure=-1 --set sun_azimuth=-132.5 --screenshot ${file})
set_tests_properties(path_gpu_raster_behind PROPERTIES FIXTURES_SETUP path_gpu_raster_behind)
path_picture(break_517 PATH_BEHIND gpu 320x180 ${behind} break=517)
path_judge(path_gpu_direct_behind_as_raster ok raster gpu:direct_behind gpu:raster_behind --allowed 0.3)
path_judge(path_gpu_break_517_is_caught WRONG raster gpu:break_517 gpu:raster_behind --allowed 0.3)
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

# A ray that has asked about 4096 holes gives up (raytrace.slang). That is no
# answer, and must be counted as none, also for the first ray of a path. Seen
# through 4000 sheets that are nothing but hole there is the sky; through 5000
# there is none, and each of the 256 pixels says so.
foreach(case "4000;0" "5000;256")
    list(GET case 0 sheets)
    list(GET case 1 cut_off)
    set(layers ${TEST_OUT}/layers_${sheets}.gltf)
    add_test(NAME path_layers_${sheets} COMMAND make_reference_scenes --layers ${sheets} ${layers})
    set_tests_properties(path_layers_${sheets} PROPERTIES FIXTURES_SETUP path_layers_${sheets})
    foreach(triangles 0 1)      # both ways to a surface; with opacity maps the hardware would not ask about holes
        set(name layers_${sheets}_${triangles})
        add_test(NAME path_cpu_${name} COMMAND path_on_cpu ${layers} 0,1,2,0,0 ${TEST_OUT}/path_cpu_${name}.png --size 16x16
            --set samples=1 --set fast_triangles=${triangles})
        vkplay_run_test(path_gpu_${name} CODE 0 REGEX "path tracer: 1 samples per pixel, 0 paths dropped, ${cut_off} rays cut off"
            ARGS --model ${layers} --validate --camera 0,1,2,0,0 --size 16x16 --set renderer=1 --set samples=1
                 --set fast_triangles=${triangles} --screenshot ${TEST_OUT}/path_gpu_${name}.png)
        set_tests_properties(path_cpu_${name} PROPERTIES PASS_REGULAR_EXPRESSION " 0 paths dropped, ${cut_off} rays cut off")
        set_tests_properties(path_cpu_${name} PROPERTIES FIXTURES_REQUIRED path_layers_${sheets})
        set_tests_properties(path_gpu_${name} PROPERTIES FIXTURES_REQUIRED "path_layers_${sheets};fast_rays;accel_plan")
    endforeach()
endforeach()

# For Ray Reconstruction each path goes through the centre of its pixel. With
# the sun as a point, no sky and nothing that glows there is then no chance
# left in the picture: two seeds, one picture. Not so when paths go anywhere
# within the pixel.
set(sun_alone bounces=1 samples=1 sky=0)
foreach(fast 0 1)     # the reference and the faster ways (below)
    foreach(centred 0 1)
        set(name centred_${centred}_fast_${fast})
        foreach(seed 0 1)
            path_picture(${name}_${seed} PATH_WIDE cpu 160x90 ${sun_alone} centred=${centred} seed=${seed} fast=${fast})
        endforeach()
        path_file(first cpu ${name}_0)
        path_file(second cpu ${name}_1)
        add_test(NAME path_cpu_${name}_two_seeds COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
        set_tests_properties(path_cpu_${name}_two_seeds PROPERTIES FIXTURES_REQUIRED "path_cpu_${name}_0;path_cpu_${name}_1")
    endforeach()
    set_tests_properties(path_cpu_centred_0_fast_${fast}_two_seeds PROPERTIES WILL_FAIL ON)
endforeach()

# ---- The faster ways (base/fast_paths.h) -------------------------------------
# Other random numbers than the reference, the same light. Nothing here goes
# to a GPU before the CPU has checked what the GPU will follow blindly.
# Labels, in the order in which to try them on a GPU after a change:
#   ctest -j1 -L fast_1_compute     as the reference, with other arithmetic
#   ctest -j1 -L fast_2_structures  with opacity micromaps in the acceleration structures
function(fast_label label)
    foreach(name ${ARGN})
        if(TEST path_gpu_${name})
            set_tests_properties(path_gpu_${name} PROPERTIES LABELS ${label})
        endif()
    endforeach()
endfunction()

# book-begin: fast-tests
# fast_variant(<name> <devices> <label> <setting>...)
function(fast_variant name devices label)
    path_picture(fast_${name}_room PATH_ROOM "${devices}" 160x96 ${room} samples=64 seed=5 ${ARGN})
    path_picture(fast_${name}_objects PATH_OBJECTS "${devices}" 160x96 exposure=-1 samples=64 seed=5 ${ARGN})
    path_picture(fast_${name}_furnace PATH_OBJECTS "${devices}" 160x96 furnace=1 sky=0.50289 samples=64 ${ARGN})
    foreach(device ${devices})
        path_judge(path_${device}_fast_${name}_room_as_reference ok same ${device}:room_a ${device}:fast_${name}_room)
        path_judge(path_${device}_fast_${name}_objects_as_reference ok same ${device}:objects ${device}:fast_${name}_objects)
        path_judge(path_${device}_fast_${name}_furnace_vanishes ok furnace ${device}:fast_${name}_furnace 0.50289)
    endforeach()
    set(names fast_${name}_room fast_${name}_objects fast_${name}_furnace)
    foreach(picture ${names})
        set_tests_properties(path_gpu_${picture} PROPERTIES FIXTURES_REQUIRED "fast_rays;accel_plan")
    endforeach()
    fast_label(${label} ${names} fast_${name}_room_as_reference fast_${name}_objects_as_reference fast_${name}_furnace_vanishes)
endfunction()
# `fast` alone leaves out what is not worth it on the GPU at hand.
set(fast_all fast=1 fast_micromaps=1 fast_groups=1)
fast_variant(triangles "cpu;gpu" fast_1_compute fast_triangles=1)
fast_variant(cones "cpu;gpu" fast_1_compute fast_cones=1)            # brings the triangles it needs
fast_variant(roulette "cpu;gpu" fast_1_compute fast_roulette=1)
fast_variant(groups gpu fast_1_compute fast_groups=1)
fast_variant(micromaps gpu fast_2_structures fast_micromaps=1)
fast_variant(all "cpu;gpu" fast_2_structures ${fast_all} fast_roulette=1)

# How wrong cones are. The scenes above cannot tell, their textures have at
# most 64 texels a side. This one is made to show it: small tiles of gold and
# glaze, whose mean is neither. The same random numbers with and without cones;
# seen on the CPU, with four seeds: 4.4 to 5.2 % less light, 14 to 15 % in the
# worst region; on the GPU 4.7 and 13.8 %. Nearly all of it is the roughness:
# a coarse mip level is rougher than its texels, to make up for the normals it
# has lost, and scatters what a tile would mirror. (With levels that are plain
# means it was 2.7 and 9.8 %; compression changes nothing.) Cones that claim the
# whole angle (mistake 90): 10 to 11 and 62 %.
set(mosaic ${CMAKE_SOURCE_DIR}/assets/models/reference/mosaic.gltf)
set(mosaic_pose 1.5,1.7,2.6,28,-18)
foreach(case "sharp;fast_triangles=1" "cones;fast_cones=1" "wide;fast_cones=1;break=90")
    list(POP_FRONT case name)
    set(settings --set samples=256 --set bounces=8)
    foreach(setting ${case})
        list(APPEND settings --set ${setting})
    endforeach()
    add_test(NAME path_cpu_mosaic_${name} COMMAND path_on_cpu ${mosaic} ${mosaic_pose} ${TEST_OUT}/path_cpu_mosaic_${name}.pfm
        --size 160x96 ${settings})
    set_tests_properties(path_cpu_mosaic_${name} PROPERTIES PASS_REGULAR_EXPRESSION " 0 paths dropped, 0 rays cut off.*wrote"
        PROCESSORS 6 TIMEOUT 180)
    vkplay_run_test(path_gpu_mosaic_${name} CODE 0 REGEX "samples per pixel, 0 paths dropped, 0 rays cut off"
        ARGS --model ${mosaic} --validate --camera ${mosaic_pose} --size 160x96 --set renderer=1 ${settings}
             --screenshot ${TEST_OUT}/path_gpu_mosaic_${name}.pfm)
    set_tests_properties(path_gpu_mosaic_${name} PROPERTIES FIXTURES_REQUIRED "fast_rays;accel_plan")
    fast_label(fast_1_compute mosaic_${name})
    foreach(device cpu gpu)
        set_tests_properties(path_${device}_mosaic_${name} PROPERTIES FIXTURES_SETUP path_${device}_mosaic_${name})
    endforeach()
endforeach()
foreach(device cpu gpu)
    foreach(case "cones;ok" "wide;WRONG")
        list(GET case 0 name)
        list(GET case 1 verdict)
        add_test(NAME path_${device}_mosaic_${name}_bias COMMAND check_path bias ${TEST_OUT}/path_${device}_mosaic_sharp.pfm
            ${TEST_OUT}/path_${device}_mosaic_${name}.pfm 3 6 18)
        set_tests_properties(path_${device}_mosaic_${name}_bias PROPERTIES PASS_REGULAR_EXPRESSION "pictures ${verdict}"
            FIXTURES_REQUIRED "path_${device}_mosaic_sharp;path_${device}_mosaic_${name}")
    endforeach()
endforeach()

# Bands that do not wait for each other change nothing, bit for bit. The one
# larger picture here: it takes several bands (5) to a sample to show it.
set(bands 640x360 bounces=16 samples=2 seed=3)
path_picture(bands_one_by_one PATH_ROOM gpu ${bands})
path_picture(bands_together PATH_ROOM gpu ${bands} fast_bands=1)
path_file(first gpu bands_one_by_one)
path_file(second gpu bands_together)
add_test(NAME path_gpu_bands_agree COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
set_tests_properties(path_gpu_bands_agree PROPERTIES FIXTURES_REQUIRED "path_gpu_bands_one_by_one;path_gpu_bands_together")
fast_label(fast_1_compute bands_one_by_one bands_together bands_agree)

# Nor does the size of the groups in which threads run. Mistake 240 forgets that
# smaller groups must be more of them.
path_picture(groups_of_64 PATH_ROOM gpu ${bands} fast=1 fast_groups=0)
path_picture(groups_of_32 PATH_ROOM gpu ${bands} fast=1 fast_groups=1)
path_picture(groups_break_240 PATH_ROOM gpu ${bands} fast=1 fast_groups=1 break=240)
path_file(first gpu groups_of_64)
path_file(second gpu groups_of_32)
add_test(NAME path_gpu_groups_agree COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
set_tests_properties(path_gpu_groups_agree PROPERTIES FIXTURES_REQUIRED "path_gpu_groups_of_64;path_gpu_groups_of_32")
path_judge(path_gpu_groups_break_240_is_caught WRONG same gpu:groups_of_64 gpu:groups_break_240)
fast_label(fast_1_compute groups_of_64 groups_of_32 groups_agree groups_break_240 groups_break_240_is_caught)

# The deliberate mistakes must be noticed here too.
foreach(mistake 20 21 22)
    path_picture(fast_break_${mistake} PATH_OBJECTS "cpu;gpu" 160x96 furnace=1 sky=0.50289 samples=64 fast=1 fast_roulette=1 break=${mistake})
    path_judge(path_cpu_fast_break_${mistake}_is_caught WRONG furnace cpu:fast_break_${mistake} 0.50289)
    path_judge(path_gpu_fast_break_${mistake}_is_caught WRONG furnace gpu:fast_break_${mistake} 0.50289)
    fast_label(fast_2_structures fast_break_${mistake} fast_break_${mistake}_is_caught)
endforeach()
foreach(mistake 23 24 25)
    path_picture(fast_break_${mistake} PATH_ROOM "cpu;gpu" 160x96 ${room} samples=64 seed=5 fast=1 fast_roulette=1 break=${mistake})
    path_judge(path_cpu_fast_break_${mistake}_is_caught WRONG same cpu:room_a cpu:fast_break_${mistake})
    path_judge(path_gpu_fast_break_${mistake}_is_caught WRONG same gpu:room_a gpu:fast_break_${mistake})
    fast_label(fast_2_structures fast_break_${mistake} fast_break_${mistake}_is_caught)
endforeach()
# book-end: fast-tests

# Camera rays find what the rasterizer draws, holes and one-sided parts
# included, whoever decides about the holes.
foreach(variant "triangles;fast_1_compute;fast_triangles=1" "micromaps;fast_2_structures;fast_micromaps=1" "all;fast_2_structures;fast=1")
    list(GET variant 0 which)
    list(GET variant 1 label)
    list(GET variant 2 setting)
    foreach(case "objects;PATH_OBJECTS;0.3" "near;PATH_NEAR;0.01")
        list(GET case 0 name)
        list(GET case 1 place)
        list(GET case 2 allowed)
        path_picture(fast_${which}_direct_${name} ${place} gpu 320x180 ${direct} ${setting})
        path_judge(path_gpu_fast_${which}_direct_${name}_as_raster ok raster gpu:fast_${which}_direct_${name} gpu:raster_${name} --allowed ${allowed})
        fast_label(${label} fast_${which}_direct_${name} fast_${which}_direct_${name}_as_raster)
    endforeach()
endforeach()
# What is measured in turns must run at all: a few frames of each choice.
vkplay_run_test(path_gpu_fast_sweep CODE 0 REGEX "path tracer: fast paths fast_micromaps"
    ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --validate --size 160x96 --set renderer=1 --set sweep=1
         --set fast_micromaps=1 --frames 20 --screenshot ${TEST_OUT}/path_gpu_sweep.png)
fast_label(fast_2_structures fast_sweep)
