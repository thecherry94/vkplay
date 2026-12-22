# Small programs that produce files we commit. Not part of the renderer.
add_executable(make_uv_grid make_uv_grid.cpp)
target_link_libraries(make_uv_grid PRIVATE vkplay_warnings stb)

# assets/models/test_scene.*
add_executable(make_test_model make_test_model.cpp)
target_link_libraries(make_test_model PRIVATE vkplay_base stb)

# assets/models/shadow_scene.*
add_executable(make_shadow_scene make_shadow_scene.cpp)
target_link_libraries(make_shadow_scene PRIVATE vkplay_base stb)

# assets/models/path_scene.*
add_executable(make_path_scene make_path_scene.cpp)
target_link_libraries(make_path_scene PRIVATE vkplay_base)

# Numbers about glTF files: counts, loading time, how tangents compare.
add_executable(model_stats model_stats.cpp)
target_link_libraries(model_stats PRIVATE vkplay_base)

# What scene data weighs on the GPU, and what packing it costs in precision.
add_executable(data_stats data_stats.cpp)
target_link_libraries(data_stats PRIVATE vkplay_base meshoptimizer bc7enc)
