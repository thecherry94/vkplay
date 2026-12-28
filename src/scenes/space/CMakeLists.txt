# The fight in space: the rules are src/game, the renderer is the scene "model" through its stage.h.
target_sources(vkplay_scenes PRIVATE space_scene.cpp fight_shown.cpp hud.cpp steering.cpp)
target_link_libraries(vkplay_scenes PUBLIC vkplay_game)

add_executable(test_space test_space.cpp)
target_link_libraries(test_space PRIVATE vkplay_scenes)
add_test(NAME space_steering_and_marks COMMAND test_space)
