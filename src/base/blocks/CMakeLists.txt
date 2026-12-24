# Compressing one number per texel. By itself, because it has to be fast in debug builds, too.
include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

add_library(vkplay_blocks STATIC bc4.cpp)
target_include_directories(vkplay_blocks PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(vkplay_blocks PRIVATE vkplay_warnings)

# To the byte what the library makes that it is made after.
add_executable(test_bc4 test_bc4.cpp)
target_link_libraries(test_bc4 PRIVATE vkplay_blocks bc7enc)
add_test(NAME bc4 COMMAND test_bc4)
