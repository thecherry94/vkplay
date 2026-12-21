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

add_executable(vkplay src/main.cpp)
target_link_libraries(vkplay PRIVATE vkplay_warnings volk)

enable_testing()
