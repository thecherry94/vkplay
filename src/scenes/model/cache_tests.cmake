# Paths that end in the radiance cache (base/radiance_cache.h) against paths
# that go to their end. Included from CMakeLists.txt, after path_tests.cmake.
#
# On the CPU by cache_on_cpu, which runs the same shaders on several threads
# and knows how sure its numbers are; on the GPU by comparing pictures. The
# table by itself: radiance_cache_on_cpu and gpu_radiance_cache.
# On a GPU after a change, in this order:
#   ctest -j1 -L cache_1_table     the table alone, without rays
#   ctest -j1 -L cache_2_pictures  small pictures with it
#   ctest -j1 -L cache_3_denoised  with Ray Reconstruction, in motion

# book-begin: cache-tests
# cache_test(<name> <verdict: ok or WRONG> <model> <camera> <option>...)
function(cache_test name verdict model camera)
    add_test(NAME path_cpu_cache_${name} COMMAND cache_on_cpu ${CMAKE_SOURCE_DIR}/assets/models/${model}.gltf ${camera} ${ARGN})
    set_tests_properties(path_cpu_cache_${name} PROPERTIES PASS_REGULAR_EXPRESSION "cache ${verdict}" TIMEOUT 300)
endfunction()
# Pictures this small would send too few paths to fill the cache: one in 25
# of 1280x720 pixels are more than all pixels here. So all of them do.
set(cache_room path_scene 0,1.5,3.5,0,0 --set bounces=16 --set cache_every=1 --reference 256)
set(cache_wall wall_scene 0,1.25,3.6,0,0 --size 192x96 --set bounces=16 --set cache_every=1 --set sun_strength=0 --set sky=0
    --reference 256 --runs 4)

# How wrong it may be: the whole picture by 0.5 %, a tile of 32x32 pixels by 3 %.
set(cache_limits --most-all 0.5 --most-tile 3)
cache_test(room ok ${cache_room} ${cache_limits})
# Its ceiling sees the panel only by way of the other surfaces, and all of them
# are dark: nothing but light from the cache, most of it mirrored at flat
# angles. Whoever divides that by what a surface reflects towards one path and
# multiplies by what it reflects towards another gets +0.8 %, a tile +4 %.
cache_test(dark ok path_scene 0,1,1.5,0,50 --set bounces=16 --set cache_every=1 --set sky=0 --set sun_strength=0 --darken 0.25
    --reference 256 --most-all 0.5 --most-tile 2.5)
# The furnace: everything reflects all light, so all is as bright as the sky.
# Paths without the cache miss 0.6 % of that as well (path_tests.cmake).
set(cache_furnace test_scene 0,1.5,7,0,0 --set bounces=16 --set cache_every=1 --set furnace=1 --set sun_strength=0 --warm 64
    --most-all 0.9 --most-tile 2.5)
cache_test(furnace ok ${cache_furnace})
# A table far too small for the scene costs time, not light: a path that fills
# it and finds no cell to end in goes on. If it ended all the same, what
# would follow would be lost: -0.7 %.
cache_test(room_small_table ok ${cache_room} --most-all 0.3 --most-tile 2 --set cache_cells=1024)
# Next door to a lit room, behind 10 cm: at most half a per cent of the light.
cache_test(wall ok ${cache_wall} --most-all 3 --most-leak 0.5)
# The sun jumps by 60 degrees: the first four frames after that. A little too
# dark, because the light of many bounces has to build up again.
set(cache_jump ${cache_room} --jump 60 --warm 48 --frames 4)
cache_test(sun_jumps ok ${cache_jump} --most-all 0.8 --most-tile 4)
# It moves on by one degree in every frame, a day in six seconds: the last frame.
set(cache_drift ${cache_room} --drift 1 --warm 32 --runs 24)
cache_test(sun_moves ok ${cache_drift} ${cache_limits})

# Deliberate mistakes (numbers: radiance_cache.slang). Where a path ends in the
# cache, the glow of that surface has to count exactly once: 260 counts it
# from the hit and from the cell, 265 from neither. Seen best where lamps are
# found by chance only: next to rays that aim at them, bounces count for little.
# 263, reading where one should not, and 264, adding without atomics, are for
# radiance_cache_on_cpu.
set(cache_by_chance ${cache_wall} --most-all 3 --set lights=0)
cache_test(break_260_is_caught WRONG ${cache_room} ${cache_limits} --set lights=0 --set break=260)       # glow counted twice
cache_test(wall_by_chance ok ${cache_by_chance})
cache_test(break_265_is_caught WRONG ${cache_by_chance} --set break=265)                 # glow not counted at all
cache_test(break_260_is_caught_too WRONG ${cache_by_chance} --set break=260)
cache_test(break_266_is_caught WRONG ${cache_furnace} --set break=266)                   # paths that fill it end in the dark
cache_test(break_261_is_caught WRONG ${cache_wall} --most-leak 0.5 --set break=261)      # both sides of a wall in one cell
cache_test(break_262_is_caught WRONG ${cache_jump} --most-all 0.8 --most-tile 4 --set break=262)   # old light never forgotten
cache_test(break_262_is_caught_too WRONG ${cache_drift} ${cache_limits} --set break=262)
# book-end: cache-tests

# The GPU gets none of this before the CPU has found it right.
function(cache_gpu_test name label)
    set_tests_properties(${name} PROPERTIES LABELS ${label} FIXTURES_REQUIRED
        "radiance_cache;cache_cpu;fast_rays;accel_plan;${ARGN}")
endfunction()
set_tests_properties(path_cpu_cache_room path_cpu_cache_wall PROPERTIES FIXTURES_SETUP cache_cpu)

set(cached cache=1 cache_every=1 fast=1)
path_picture(cache_room PATH_ROOM gpu 160x96 ${room} samples=64 seed=5 ${cached})
path_picture(cache_small_table PATH_ROOM gpu 160x96 ${room} samples=64 seed=5 ${cached} cache_cells=1024)
path_judge(path_gpu_cache_room_as_reference ok same gpu:room_a gpu:cache_room)
path_judge(path_gpu_cache_small_table_as_reference ok same gpu:room_a gpu:cache_small_table)
path_picture(cache_glow_twice PATH_ROOM gpu 160x96 ${room} samples=64 seed=5 ${cached} lights=0 break=260)
path_judge(path_gpu_cache_break_260_is_caught WRONG same gpu:room_a gpu:cache_glow_twice)
foreach(name room small_table glow_twice)
    cache_gpu_test(path_gpu_cache_${name} cache_2_pictures)
endforeach()
set_tests_properties(path_gpu_cache_room_as_reference path_gpu_cache_small_table_as_reference path_gpu_cache_break_260_is_caught
    PROPERTIES LABELS cache_2_pictures)
# Switched off it changes nothing, bit for bit.
path_picture(cache_off PATH_ROOM gpu 160x96 ${room} samples=16 seed=3 cache=0 cache_every=2)
path_file(first gpu room_few_a)
path_file(second gpu cache_off)
add_test(NAME path_gpu_cache_off_is_reference COMMAND ${CMAKE_COMMAND} -E compare_files ${first} ${second})
set_tests_properties(path_gpu_cache_off_is_reference PROPERTIES FIXTURES_REQUIRED "path_gpu_room_few_a;path_gpu_cache_off" LABELS cache_2_pictures)
# The two views of the cells, at the size of a real frame, with the log's words.
foreach(view 1 2)
    vkplay_run_test(path_gpu_cache_view_${view} CODE 0 REGEX "radiance cache: [0-9.]+ % of 1048576 cells in use .* samples refused"
        ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/wall_scene.gltf --validate --size 1280x720 --camera 0,1.25,3.6,0,0 --set renderer=1
             --set cache=1 --set cache_view=${view} --set samples=16 --set fast=1 --set tonemapper=2 --set sky=0 --set sun_strength=0
             --screenshot ${TEST_OUT}/path_gpu_cache_view_${view}.png)
    cache_gpu_test(path_gpu_cache_view_${view} cache_2_pictures)
endforeach()
if(TEST dlss_rr_renderer_1)
    vkplay_run_test(path_gpu_cache_denoised CODE 0 REGEX "Ray Reconstruction: performance, 320x180 to 640x360.*radiance cache: [0-9.]+ % of"
        ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/path_scene.gltf --camera 0,1.5,3.5,0,0 --path move:0.01,0,0 --size 640x360 --frames 32
             --validate --set renderer=1 --set upscaler=3 --set quality=3 --set cache=1 --set fast=1 --set tonemapper=2
             --screenshot ${TEST_OUT}/path_gpu_cache_denoised.png)
    cache_gpu_test(path_gpu_cache_denoised cache_3_denoised)
    set_tests_properties(path_gpu_cache_denoised PROPERTIES RUN_SERIAL ON TIMEOUT 120)
endif()
