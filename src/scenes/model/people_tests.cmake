# People in the streets (base/people.h). Included after skin_tests.cmake.
#   people                 the text, rounds, feet, kerbs, joining a scene; no GPU (src/base/tests/test_people.cpp)
#   people_yard            four cats in a yard, followed for five minutes on the CPU (tools/check_people)
#   people_gpu_*, trails_gpu_cats_*   the renderer with them
#   going_round            people who go round somebody; no GPU (src/base/tests/test_going_round.cpp). people_gpu_way*: with the camera
#   glances                people who look at somebody that comes close; no GPU (src/base/tests/test_glances.cpp)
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

# Whoever cannot be noticed is not bent (base/unwatched.h). For ten frames the camera looks away from the cats, 26 metres away; then
# it has turned round to them. Three frames later the picture must be the one in which they were always bent, to the last bit.
# 567: nobody wakes up again. (561, those who wake up have come from the wrong place, cannot be seen here: they come into the picture from
# its edge, where nobody has a memory of them. The test `skin` looks after it.)
set(unseen ${yard} --validate --camera 0,1.2,26,180,-2 --path turn:14 --size 1280x720 --frames 14 --set people=1 --set renderer=2 --set upscaler=1 --set sun_size=0.53)
foreach(case "always;1;0" "unseen;0;0" "break_567;0;567")
    list(GET case 0 name)
    list(GET case 1 all)
    list(GET case 2 mistake)
    vkplay_run_test(people_gpu_turn_${name} CODE 0 ARGS --model ${unseen} --set bend_unseen=${all} --set break=${mistake} --screenshot ${TEST_OUT}/people_gpu_turn_${name}.png)
    if(NOT name STREQUAL "always")
        moving_same(people_gpu_turn_${name} people_gpu_turn_always ${mistake})
    endif()
endforeach()

# Somebody stands at a stall of the town and looks at the camera that is suddenly there (base/glances.h; what it looks like is tested without
# a card). Two frames in flight must not share what follows from it; and there must be something to see.
set(glance_scene --model ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf --validate --camera 42.05,1.60,-28.60,103,0 --size 640x360 --frames 70
    --set people=1 --set sun_strength=0 --set exposure=1.5)
vkplay_run_test(people_gpu_glance CODE 0 ARGS ${glance_scene} --set glances=1 --screenshot ${TEST_OUT}/people_gpu_glance.png)
vkplay_run_test(people_gpu_glance_late CODE 0 ARGS ${glance_scene} --set glances=1 --late --screenshot ${TEST_OUT}/people_gpu_glance_late.png)
vkplay_run_test(people_gpu_glance_off CODE 0 ARGS ${glance_scene} --screenshot ${TEST_OUT}/people_gpu_glance_off.png)
moving_same(people_gpu_glance_late people_gpu_glance 0)
moving_same(people_gpu_glance_off people_gpu_glance different)
# And the camera stands in the way of a man who comes down the long street: after four seconds he is about to pass it (base/going_round.h).
set(way_scene --model ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf --validate --camera 40.2,1.62,-70.5,180,-3 --size 640x360 --frames 240 --set people=1 --set sun_strength=0 --set exposure=1.5)
vkplay_run_test(people_gpu_way CODE 0 ARGS ${way_scene} --set make_way=1 --screenshot ${TEST_OUT}/people_gpu_way.png)
vkplay_run_test(people_gpu_way_late CODE 0 ARGS ${way_scene} --set make_way=1 --late --screenshot ${TEST_OUT}/people_gpu_way_late.png)
vkplay_run_test(people_gpu_way_off CODE 0 ARGS ${way_scene} --screenshot ${TEST_OUT}/people_gpu_way_off.png)
moving_same(people_gpu_way_late people_gpu_way 0)
moving_same(people_gpu_way_off people_gpu_way different)
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/downloaded/people/people.gltf)
    foreach(test people_gpu_glance people_gpu_glance_late people_gpu_glance_off people_gpu_glance_late_same_picture people_gpu_glance_off_same_picture
                 people_gpu_way people_gpu_way_late people_gpu_way_off people_gpu_way_late_same_picture people_gpu_way_off_same_picture)
        set_tests_properties(${test} PROPERTIES DISABLED ON)
    endforeach()
endif()

# Do they leave trails? One walks past, close by and twice as fast as usual. 162: nobody is told how their vertices have come.
set(trails_cats_place -DMODEL=${yard} -DPOSE=-0.2,0.3,0.75,90,-10 "-DOPTIONS=--set people=1")
set(trails_cats_light "sun_size=0.53")
# RTX 3080, 2026-12-24: 2.1 % with ours. Ray Reconstruction 1.0 %, and 1.9 with the mistake; the worst tile is an ear, 10 %.
trails(gpu_cats_ours cats 640x360 3 45 "renderer=2 upscaler=1" SPEED 2)
if(VKPLAY_DLSS AND VKPLAY_DLSS_RR)
    trails(gpu_cats_reconstruction cats 640x360 1.5 15 "renderer=2 upscaler=3 quality=3" SPEED 2 MISTAKES 162)
endif()
foreach(test people_gpu_small people_gpu_rays people_gpu_usual people_gpu_late people_gpu_turn_always people_gpu_turn_unseen people_gpu_turn_break_567 people_gpu_glance people_gpu_glance_late people_gpu_glance_off)
    set_property(TEST ${test} APPEND PROPERTY FIXTURES_REQUIRED accel_plan)
endforeach()
