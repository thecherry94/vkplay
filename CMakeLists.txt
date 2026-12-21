cmake_minimum_required(VERSION 3.25)
project(vkplay LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Vulkan headers come from the SDK. We never link vulkan-1.lib: volk loads
# the functions at run time.
find_package(Vulkan REQUIRED)

# ---- Third-party code, pinned -------------------------------------------
include(FetchContent)

set(VOLK_PULL_IN_VULKAN OFF CACHE BOOL "" FORCE)
set(VOLK_STATIC_DEFINES VK_USE_PLATFORM_WIN32_KHR CACHE STRING "" FORCE)
FetchContent_Declare(volk
    GIT_REPOSITORY https://github.com/zeux/volk.git
    GIT_TAG vulkan-sdk-1.4.370.0   # keep in step with the installed Vulkan SDK
    GIT_SHALLOW ON SYSTEM)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW ON SYSTEM)

FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
    GIT_SHALLOW ON SYSTEM)

FetchContent_Declare(VulkanMemoryAllocator
    GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
    GIT_TAG v3.5.0
    GIT_SHALLOW ON SYSTEM)

# stb has no CMake project; SOURCE_SUBDIR points nowhere so only the
# download happens.
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
    SOURCE_SUBDIR does-not-exist)

FetchContent_MakeAvailable(volk glfw glm VulkanMemoryAllocator stb)

target_link_libraries(volk PUBLIC Vulkan::Headers)

add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})

# ---- Our code --------------------------------------------------------------
add_library(vkplay_warnings INTERFACE)
target_compile_options(vkplay_warnings INTERFACE /W4 /permissive- /utf-8)
target_compile_definitions(vkplay_warnings INTERFACE
    _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)

# Everything except main() lives in vkplay_core so tests can link it.
add_library(vkplay_core STATIC
    src/app.cpp
    src/gpu.cpp
    src/image_io.cpp
    src/log.cpp
    src/options.cpp
    src/platform.cpp
    src/renderer.cpp
    src/swapchain.cpp
    src/vma_impl.cpp
)
target_include_directories(vkplay_core PUBLIC src)
target_compile_definitions(vkplay_core PUBLIC
    VK_NO_PROTOTYPES                   # all Vulkan calls go through volk
    GLFW_INCLUDE_NONE                  # GLFW must not pull in its own GL/Vulkan headers
    VMA_STATIC_VULKAN_FUNCTIONS=0      # VMA gets its function pointers from volk
    VMA_DYNAMIC_VULKAN_FUNCTIONS=0)
target_link_libraries(vkplay_core PUBLIC
    vkplay_warnings volk glfw glm::glm GPUOpen::VulkanMemoryAllocator stb)

add_executable(vkplay src/main.cpp)
target_link_libraries(vkplay PRIVATE vkplay_core)

include(cmake/Shaders.cmake)
vkplay_compile_shaders(vkplay shaders/triangle.slang)

# ---- Tests -----------------------------------------------------------------
enable_testing()
set(TEST_OUT ${CMAKE_BINARY_DIR}/test-out)

# vkplay_run_test(<name> CODE <exit code> [REGEX <re>] [WORKDIR <dir>] ARGS <vkplay args...>)
# Runs vkplay and checks its exit code and (optionally) its output.
function(vkplay_run_test name)
    cmake_parse_arguments(T "" "CODE;REGEX;WORKDIR" "ARGS" ${ARGN})
    set(cmd "$<TARGET_FILE:vkplay>" ${T_ARGS})
    string(REPLACE ";" "\\;" cmd "${cmd}")
    set(defs "-DCMD=${cmd}" "-DEXPECT_CODE=${T_CODE}")
    if(DEFINED T_REGEX)
        list(APPEND defs "-DEXPECT_REGEX=${T_REGEX}")
    endif()
    if(DEFINED T_WORKDIR)
        list(APPEND defs "-DWORKDIR=${T_WORKDIR}")
    endif()
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND} ${defs} -P ${CMAKE_SOURCE_DIR}/tests/run_expect.cmake)
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()

add_executable(test_options tests/test_options.cpp)
target_link_libraries(test_options PRIVATE vkplay_core)
add_test(NAME options COMMAND test_options)

vkplay_run_test(bad_usage CODE 2 REGEX "Usage" ARGS --bogus)

vkplay_run_test(list_gpus CODE 0 REGEX "selected: " ARGS --list-gpus)
vkplay_run_test(gpu_not_found CODE 1 REGEX "no-such-gpu" ARGS --gpu no-such-gpu --list-gpus)

# Screenshot tests: render with a hidden window, then inspect the PNG.
# They run from TEST_OUT, not the executable's directory, so a shader lookup
# that depends on the working directory would fail here.
add_executable(check_image tests/check_image.cpp)
target_link_libraries(check_image PRIVATE vkplay_warnings stb)

vkplay_run_test(screenshot CODE 0 WORKDIR ${TEST_OUT}
    ARGS --validate --screenshot ${TEST_OUT}/shot.png)
add_test(NAME screenshot_content COMMAND check_image ${TEST_OUT}/shot.png 1280 720)
set_tests_properties(screenshot PROPERTIES FIXTURES_SETUP shot)
set_tests_properties(screenshot_content PROPERTIES FIXTURES_REQUIRED shot)

vkplay_run_test(screenshot_4k CODE 0 WORKDIR ${TEST_OUT}
    ARGS --validate --screenshot ${TEST_OUT}/shot_4k.png --size 3840x2160)
add_test(NAME screenshot_4k_content COMMAND check_image ${TEST_OUT}/shot_4k.png 3840 2160)
set_tests_properties(screenshot_4k PROPERTIES FIXTURES_SETUP shot_4k)
set_tests_properties(screenshot_4k_content PROPERTIES FIXTURES_REQUIRED shot_4k)

vkplay_run_test(screenshot_bad_path CODE 1 REGEX "no-such-dir" WORKDIR ${TEST_OUT}
    ARGS --screenshot ${TEST_OUT}/no-such-dir/x.png)

# Visible window that resizes, minimises, restores and closes itself.
vkplay_run_test(selftest CODE 0 WORKDIR ${TEST_OUT} ARGS --validate --selftest)

# The self-check itself: a validation error must end in exit code 3, and
# synchronisation validation must be switched on. --inject-error commits a
# deliberate offence of each kind.
vkplay_run_test(validation_error_exit_code CODE 3 REGEX "validation error" WORKDIR ${TEST_OUT}
    ARGS --validate --inject-error validation --list-gpus)
vkplay_run_test(sync_validation_enabled CODE 3 REGEX "WRITE_AFTER_WRITE" WORKDIR ${TEST_OUT}
    ARGS --validate --inject-error sync --list-gpus)
