# The rules of the space game: plain C++ without Vulkan, a window or a scene. What is drawn of it is src/scenes/space.

# The two files of the foundation that the rules may use, compiled once more. vkplay_base would bring Vulkan, GLFW and ImGui
# along. In vkplay, which links both libraries, the linker takes these functions from whichever comes first.
add_library(vkplay_game_words STATIC ../base/log.cpp ../base/platform.cpp)
target_include_directories(vkplay_game_words PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(vkplay_game_words PUBLIC vkplay_warnings)

add_library(vkplay_game STATIC
    ambush.cpp raiders.cpp aside.cpp
    chatter.cpp
    fight.cpp
    journey.cpp
    life/about.cpp
    life/contact.cpp
    life/desk.cpp
    life/docking.cpp
    life/fitting.cpp
    life/highway.cpp
    life/life.cpp
    life/market.cpp
    life/posts.cpp
    life/practice.cpp
    life/purse.cpp
    life/workshop.cpp
    life/raid.cpp
    life/standing.cpp
    life/talk.cpp
    life/traffic.cpp
    nest.cpp
    pilots/captain.cpp
    pilots/gunner.cpp
    pilots/pilot.cpp
    save.cpp
    signs.cpp
    sim/den.cpp
    sim/drive.cpp
    sim/burst.cpp
    sim/ability.cpp
    sim/wrecks.cpp
    sim/power.cpp
    sim/flight.cpp
    sim/great.cpp
    story/night.cpp
    story/night_words.cpp
    sim/hull.cpp
    sim/lane.cpp
    sim/parts.cpp
    sim/pull.cpp
    sim/station.cpp
    sim/system.cpp
    sim/touch.cpp
    sim/tuning.cpp
    sim/ways.cpp
    sim/weapons.cpp
    sim/world.cpp)
target_link_libraries(vkplay_game PUBLIC glm::glm vkplay_game_words)

# One test program for each file of rules. None needs a card, a window or a sound device.
file(MAKE_DIRECTORY ${TEST_OUT}/runs/game)
foreach(name career flight ability wrecks burst power tuning touch hull station system fast_drive weapons arms guns giants great night raiders fight journey ambush lane nest ways chatter contact trade workshop practice save parts corvette petrel climb fitting)
    add_executable(test_${name} tests/test_${name}.cpp)
    target_link_libraries(test_${name} PRIVATE vkplay_game)
    target_compile_definitions(test_${name} PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
    add_test(NAME game_${name} COMMAND test_${name} WORKING_DIRECTORY ${TEST_OUT}/runs/game)
    set_tests_properties(game_${name} PROPERTIES TIMEOUT 300)
endforeach()
add_test(NAME game_career_fights COMMAND test_career fights 60 WORKING_DIRECTORY ${TEST_OUT}/runs/game)
set_tests_properties(game_career_fights PROPERTIES TIMEOUT 300)
# This one takes longer: its parts run side by side.
add_executable(test_life tests/test_life.cpp)
target_link_libraries(test_life PRIVATE vkplay_game)
target_compile_definitions(test_life PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
foreach(part economy ways lost near highway raids groups)
    add_test(NAME game_life_${part} COMMAND test_life ${part} WORKING_DIRECTORY ${TEST_OUT}/runs/game)
    set_tests_properties(game_life_${part} PROPERTIES TIMEOUT 300)
endforeach()
