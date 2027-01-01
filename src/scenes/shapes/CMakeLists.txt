target_sources(vkplay_scenes PRIVATE shapes_scene.cpp sample_display.cpp)

vkplay_compile_shaders(shapes_shaders shapes.slang)
add_dependencies(vkplay_scenes shapes_shaders)

# Tests: render without a window, then inspect the PNG. check_shapes
# makes its assertions about points in the world and finds their pixels
# with the renderer's own camera maths, so it needs the pose it was shot from.
add_executable(check_shapes check_shapes.cpp)
target_link_libraries(check_shapes PRIVATE vkplay_base)

set(SHAPES_START_POSE "0,1.5,4,0,-12")   # ShapesScene::start_pose()

# shapes_test(<name> <width> <height> <pose> <mode> [extra vkplay args...])
# adds the test <name> (render) and <name>_content (inspect).
function(shapes_test name width height pose mode)
    vkplay_run_test(${name} CODE 0
        ARGS --scene shapes --validate --size ${width}x${height} --screenshot ${TEST_OUT}/${name}.png ${ARGN})
    add_test(NAME ${name}_content
        COMMAND check_shapes ${TEST_OUT}/${name}.png ${width} ${height} ${pose} ${mode})
    set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name}_png)
    set_tests_properties(${name}_content PROPERTIES FIXTURES_REQUIRED ${name}_png)
endfunction()

# The scene's own start pose.
shapes_test(shapes_start 1280 720 ${SHAPES_START_POSE} start)

# From behind: the sphere is now in front of the cube, so occlusion is the
# depth buffer's doing and not the drawing order's.
shapes_test(shapes_back 1280 720 "0,1.5,-5,180,-12" back --camera 0,1.5,-5,180,-12)

# A tall image: nothing may be stretched, the same world points must be hit.
shapes_test(shapes_tall 400 900 ${SHAPES_START_POSE} start)

# From 200 m straight above, 64x64: every pixel covers several ground squares.
shapes_test(shapes_mips 64 64 "3,200,3,0,-90" mips --camera 3,200,3,0,-90)

# The assets folder exists but the texture is not in it.
file(MAKE_DIRECTORY ${TEST_OUT}/empty_assets)
vkplay_run_test(shapes_missing_texture CODE 1 REGEX "uv_grid.png"
    ARGS --scene shapes --assets ${TEST_OUT}/empty_assets --screenshot ${TEST_OUT}/shapes_missing_texture.png)

# The UI panel: the same frame with --ui must differ from shapes_start inside
# the panel's rectangle (base/ui.h: kPanel*) and nowhere else.
add_executable(check_ui check_ui.cpp)
target_link_libraries(check_ui PRIVATE vkplay_base)

vkplay_run_test(shapes_ui CODE 0
    ARGS --scene shapes --validate --ui --screenshot ${TEST_OUT}/shapes_ui.png)
add_test(NAME shapes_ui_content
    COMMAND check_ui ${TEST_OUT}/shapes_start.png ${TEST_OUT}/shapes_ui.png 10 10 360 240)
set_tests_properties(shapes_ui PROPERTIES FIXTURES_SETUP shapes_ui_png)
set_tests_properties(shapes_ui_content PROPERTIES FIXTURES_REQUIRED "shapes_start_png;shapes_ui_png")

# A display with light of its own (base/ui_light.h; sample_display.cpp), through the whole program; test_ui_light asks whether the light is
# right. Once it is no longer asked for, nothing of it is left: the same bytes as if nobody had ever wanted it.
set(display_args --scene shapes --ui --set display=1)
vkplay_run_test(shapes_display CODE 0 ARGS ${display_args} --validate --screenshot ${TEST_OUT}/shapes_display.png)
vkplay_run_test(shapes_display_lit CODE 0 ARGS ${display_args} --validate-shaders --set glow=0.5 --set backdrop=1 --screenshot ${TEST_OUT}/shapes_display_lit.png)
vkplay_run_test(shapes_display_was_lit CODE 0 ARGS ${display_args} --validate --set glow=0.5@2 --set backdrop=1@3 --set glow=0@6 --set backdrop=0@7 --frames 10
    --screenshot ${TEST_OUT}/shapes_display_was_lit.png)
add_test(NAME shapes_display_leaves_no_trace COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/shapes_display_was_lit.png ${TEST_OUT}/shapes_display.png)
add_test(NAME shapes_display_shines COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/shapes_display_lit.png ${TEST_OUT}/shapes_display.png)
set_tests_properties(shapes_display shapes_display_lit shapes_display_was_lit PROPERTIES FIXTURES_SETUP shapes_displays)
set_tests_properties(shapes_display_leaves_no_trace shapes_display_shines PROPERTIES FIXTURES_REQUIRED shapes_displays)
set_tests_properties(shapes_display_shines PROPERTIES WILL_FAIL ON)
# In a window the shaders are made on another thread, and the sizes change.
vkplay_run_test(shapes_display_selftest CODE 0 ARGS --scene shapes --validate --selftest --set display=1 --set glow=0.5 --set backdrop=1)
set_tests_properties(shapes_display_selftest PROPERTIES RUN_SERIAL ON)
