# --set copies=N: the model many times beside each other (base/model_copies.h).

# One copy is the model itself, to the bit; in the middle of many it still
# stands where it stood.
foreach(copies 1 9)
    vkplay_run_test(copies_${copies} CODE 0 ARGS --scene model --validate --camera ${MODEL_POSE} --set copies=${copies} --screenshot ${TEST_OUT}/copies_${copies}.png)
    set_tests_properties(copies_${copies} PROPERTIES FIXTURES_SETUP copies_${copies})
endforeach()
add_test(NAME copies_one_is_the_model COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/copies_1.png ${TEST_OUT}/model_lit.png)
set_tests_properties(copies_one_is_the_model PROPERTIES FIXTURES_REQUIRED "copies_1;model_lit_png")
add_test(NAME copies_9_keep_the_model COMMAND check_model ${TEST_OUT}/copies_9.png ${MODEL_POSE} lit)
set_tests_properties(copies_9_keep_the_model PROPERTIES FIXTURES_REQUIRED copies_9)

# From above, over many copies at once: rays find each where it is drawn. Not if
# the rasterizer has each at its neighbour's place (mistake 360).
set(ABOVE 10,30,45,0,-35)
foreach(mistake 0 360)
    vkplay_run_test(copies_rays_${mistake} CODE 0 ARGS --scene model --validate --camera ${ABOVE} --set copies=16 --set view=8 --set tonemapper=2 --set break=${mistake}
        --screenshot ${TEST_OUT}/copies_rays_${mistake}.png)
    add_test(NAME copies_rays_${mistake}_content COMMAND check_model ${TEST_OUT}/copies_rays_${mistake}.png ${ABOVE} rays)
    set_tests_properties(copies_rays_${mistake} PROPERTIES FIXTURES_SETUP copies_rays_${mistake})
    set_tests_properties(copies_rays_${mistake}_content PROPERTIES FIXTURES_REQUIRED copies_rays_${mistake})
endforeach()
set_tests_properties(copies_rays_360_content PROPERTIES PASS_REGULAR_EXPRESSION "disagree around")

# Copies share their triangles in one piece (base/compact_triangles.h), and each
# hit is brought to its own copy. By the same random numbers that must be the
# light of the plain way, wet stones and all; 104: they are all taken for the first.
set(copies_yard --model ${CMAKE_SOURCE_DIR}/assets/models/reference/lamps.gltf --camera 0.3,2.4,3.6,20,-24 --size 256x160 --validate --set copies=9
    --set rain=1 --set rings=0 --set time=0 --set sun_size=0.53 --set renderer=1 --set samples=16 --set bounces=3)
foreach(case plain:fast=0:0 shared:fast=1:0 each:fast=1:0 break_104:fast=1:104)
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 way)
    list(GET case 1 fast)
    list(GET case 2 mistake)
    set(share 1)
    if(way STREQUAL "each")
        set(share 0)
    endif()
    vkplay_run_test(copies_light_${way} CODE 0 REGEX "triangles in one piece" ARGS ${copies_yard} --set ${fast} --set fast_cones=0 --set share_triangles=${share}
        --set break=${mistake} --screenshot ${TEST_OUT}/copies_light_${way}.pfm)
    set_tests_properties(copies_light_${way} PROPERTIES FIXTURES_SETUP copies_light TIMEOUT 180)
endforeach()
foreach(way shared each)
    add_test(NAME copies_light_${way}_is_right COMMAND compare_light ${TEST_OUT}/copies_light_${way}.pfm ${TEST_OUT}/copies_light_plain.pfm --at-most 0.5 --mean-within 0.001)
    set_tests_properties(copies_light_${way}_is_right PROPERTIES FIXTURES_REQUIRED copies_light)
endforeach()
add_test(NAME copies_light_break_104_is_caught COMMAND compare_light ${TEST_OUT}/copies_light_break_104.pfm ${TEST_OUT}/copies_light_plain.pfm --at-most 0.5 --mean-within 0.001)
set_tests_properties(copies_light_break_104_is_caught PROPERTIES FIXTURES_REQUIRED copies_light PASS_REGULAR_EXPRESSION "light WRONG")

# More than a million triangles in the world: repeated ones are kept once. Without the table the rays ask the vertices. The answer is logged with its numbers.
set(copies_many --scene model --validate --camera ${MODEL_POSE} --size 160x90 --frames 2 --set renderer=2 --set copies=100)
vkplay_run_test(copies_many_in_one_piece CODE 0 REGEX "triangles in one piece: 1 MiB beside about .*: yes.*13844 triangles in one piece each" ARGS ${copies_many} --screenshot ${TEST_OUT}/copies_many_in_one_piece.png)
vkplay_run_test(copies_many_from_vertices CODE 0 REGEX "not wanted, so rays ask the vertices" WITHOUT "triangles in one piece each" ARGS ${copies_many} --set share_triangles=4 --screenshot ${TEST_OUT}/copies_many_from_vertices.png)

# What cannot be numbered is refused, before anything reaches the card.
vkplay_run_test(copies_too_many CODE 1 REGEX "copies=1000000 is refused: .* can be numbered" ARGS --scene model --set copies=1000000 --screenshot ${TEST_OUT}/copies_too_many.png)
