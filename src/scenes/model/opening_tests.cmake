# What happens before the first picture. tools/measure/opening.py measures it.

# The paths' shaders are the largest and are asked for as soon as the model is read, by a guess of what
# the first frame will need. A wrong guess is made good while the picture waits, and the log says so.
set(opening_lane --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_walker.gltf --size 160x90 --frames 1 --set renderer=2)
set(opening_town ${opening_lane} --set copies=16)
set(opening_rain ${opening_lane} --set rain=1)
set(opening_shadows ${opening_lane} --set moving_shadows=1)
set(opening_court --model ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf --size 160x90 --frames 1 --set renderer=2 --set upscaler=1)
set(opening_scene --scene model --size 160x90 --frames 1 --set renderer=2)
foreach(name lane town rain shadows court scene)
    vkplay_run_test(opening_guess_${name} CODE 0 WITHOUT "while a picture waits" ARGS ${opening_${name}} --validate --screenshot ${TEST_OUT}/opening_guess_${name}.png)
    set_tests_properties(opening_guess_${name} PROPERTIES TIMEOUT 180)
endforeach()
vkplay_run_test(opening_guess_break_442 CODE 0 REGEX "while a picture waits" ARGS ${opening_rain} --set break=442 --screenshot ${TEST_OUT}/opening_guess_break_442.png)
set_tests_properties(opening_guess_break_442 PROPERTIES TIMEOUT 180)

# Whoever waits before a window reads what for.
vkplay_run_test(opening_page_selftest CODE 0 REGEX "says what it is waiting for.*first picture came" ARGS --scene model --validate --pace 10 --size 640x360)
set_tests_properties(opening_page_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 120)
# Somebody resizes the window meanwhile, also while the scene makes its images for the size it had before.
vkplay_run_test(opening_resize_selftest CODE 0 REGEX "says what it is waiting for.*first picture came" WITHOUT "but the scene was told" ARGS --scene model --validate --pace 10
    --size 640x360 --inject-error resize)
set_tests_properties(opening_resize_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 120)
