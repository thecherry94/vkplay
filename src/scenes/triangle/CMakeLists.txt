target_sources(vkplay_scenes PRIVATE triangle_scene.cpp)

vkplay_compile_shaders(triangle_shaders triangle.slang)
add_dependencies(vkplay_scenes triangle_shaders)

# Tests: render with a hidden window, then inspect the PNG. They run from
# TEST_OUT, not the executable's directory, so a shader lookup that depends
# on the working directory would fail here.
add_executable(check_triangle check_triangle.cpp)
target_link_libraries(check_triangle PRIVATE vkplay_warnings stb)

vkplay_run_test(triangle_screenshot CODE 0 WORKDIR ${TEST_OUT}
    ARGS --scene triangle --validate --screenshot ${TEST_OUT}/triangle.png)
add_test(NAME triangle_screenshot_content COMMAND check_triangle ${TEST_OUT}/triangle.png 1280 720)
set_tests_properties(triangle_screenshot PROPERTIES FIXTURES_SETUP triangle_png)
set_tests_properties(triangle_screenshot_content PROPERTIES FIXTURES_REQUIRED triangle_png)

# Larger than most displays: the image must still be exactly the requested size.
vkplay_run_test(triangle_screenshot_4k CODE 0 WORKDIR ${TEST_OUT}
    ARGS --scene triangle --validate --screenshot ${TEST_OUT}/triangle_4k.png --size 3840x2160)
add_test(NAME triangle_screenshot_4k_content COMMAND check_triangle ${TEST_OUT}/triangle_4k.png 3840 2160)
set_tests_properties(triangle_screenshot_4k PROPERTIES FIXTURES_SETUP triangle_4k_png)
set_tests_properties(triangle_screenshot_4k_content PROPERTIES FIXTURES_REQUIRED triangle_4k_png)
