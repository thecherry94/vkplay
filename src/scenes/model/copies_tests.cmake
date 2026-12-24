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

# What cannot be numbered is refused, before anything reaches the card.
vkplay_run_test(copies_too_many CODE 1 REGEX "copies=1000000 is refused: .* can be numbered" ARGS --scene model --set copies=1000000 --screenshot ${TEST_OUT}/copies_too_many.png)
