# The scenes. Each folder adds its sources, shaders and tests to vkplay_scenes.
# New scene: add its folder here and an entry in scenes.cpp.
add_library(vkplay_scenes STATIC scenes.cpp)
target_link_libraries(vkplay_scenes PUBLIC vkplay_base)

add_subdirectory(triangle)
add_subdirectory(shapes)
add_subdirectory(model)
add_subdirectory(space)
