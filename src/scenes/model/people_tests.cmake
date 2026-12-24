# People in the streets (base/people.h). Included after skin_tests.cmake.
#   people                 the text, rounds, feet, kerbs, joining a scene; no GPU (src/base/tests/test_people.cpp)
#   people_yard            four cats in a yard, followed for five minutes on the CPU (tools/check_people)
#   people_gpu_*, trails_gpu_cats_*   the renderer with them
# Cats, because they are ours. The people of the town are somebody else's and have to be fetched: people_town.
set(yard ${CMAKE_SOURCE_DIR}/assets/models/yard/yard.gltf)
add_test(NAME people_yard COMMAND check_people ${yard} seconds=300)
# 480: feet go with the body, 481: nobody notices a kerb, 482: a round ends where its last step happens to end. (483, 484: in `people`.)
foreach(mistake "480;soles slide" "481;the ground is" "482;jumps by")
    list(POP_BACK mistake says)
    add_test(NAME people_yard_break_${mistake} COMMAND check_people ${yard} seconds=60 break=${mistake})
    set_tests_properties(people_yard_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*${says}")
endforeach()
set_tests_properties(people_yard people_yard_break_480 people_yard_break_481 people_yard_break_482 PROPERTIES TIMEOUT 300)

set(yard_pose 0.1,0.5,2.0,39,-14)
set(yard_scene --model ${yard} --validate --camera ${yard_pose} --set people=1)
vkplay_run_test(people_gpu_small CODE 0 REGEX "4 people in the streets" ARGS ${yard_scene} --size 64x64 --screenshot ${TEST_OUT}/people_gpu_small.png)
# Rays find them where the rasterizer draws them, while they walk.
vkplay_run_test(people_gpu_rays CODE 0 ARGS ${yard_scene} --frames 40 --set view=8 --set tonemapper=2 --screenshot ${TEST_OUT}/people_gpu_rays.png)
add_test(NAME people_gpu_rays_content COMMAND check_model ${TEST_OUT}/people_gpu_rays.png ${yard_pose} rays)
set_tests_properties(people_gpu_rays PROPERTIES FIXTURES_SETUP people_gpu_rays)
set_tests_properties(people_gpu_rays_content PROPERTIES FIXTURES_REQUIRED people_gpu_rays)
# Two frames in flight: each has its own joints.
vkplay_run_test(people_gpu_usual CODE 0 ARGS ${yard_scene} --size 640x360 --frames 12 --screenshot ${TEST_OUT}/people_gpu_usual.png)
vkplay_run_test(people_gpu_late CODE 0 ARGS ${yard_scene} --size 640x360 --frames 12 --late --screenshot ${TEST_OUT}/people_gpu_late.png)
moving_same(people_gpu_late people_gpu_usual 0)

# Do they leave trails? One walks past, close by and twice as fast as usual. 162: nobody is told how their vertices have come.
set(trails_cats_place -DMODEL=${yard} -DPOSE=-0.2,0.3,0.75,90,-10 "-DOPTIONS=--set people=1")
set(trails_cats_light "sun_size=0.53")
# RTX 3080, 2026-12-24: 2.1 % with ours. Ray Reconstruction 1.0 %, and 1.9 with the mistake; the worst tile is an ear, 10 %.
trails(gpu_cats_ours cats 640x360 3 45 "renderer=2 upscaler=1" SPEED 2)
if(VKPLAY_DLSS AND VKPLAY_DLSS_RR)
    trails(gpu_cats_reconstruction cats 640x360 1.5 15 "renderer=2 upscaler=3 quality=3" SPEED 2 MISTAKES 162)
endif()
foreach(test people_gpu_small people_gpu_rays people_gpu_usual people_gpu_late)
    set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED accel_plan)
endforeach()
