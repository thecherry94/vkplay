# Small programs that produce files we commit. Not part of the renderer.
add_executable(make_uv_grid make_uv_grid.cpp)
target_link_libraries(make_uv_grid PRIVATE vkplay_warnings stb)

# assets/models/test_scene.*
add_executable(make_test_model make_test_model.cpp)
target_link_libraries(make_test_model PRIVATE vkplay_base stb)

# assets/models/shadow_scene.*
add_executable(make_shadow_scene make_shadow_scene.cpp)
target_link_libraries(make_shadow_scene PRIVATE vkplay_base stb)

# assets/models/reference/*
add_executable(make_reference_scenes make_reference_scenes.cpp)
target_link_libraries(make_reference_scenes PRIVATE vkplay_warnings glm::glm stb)
