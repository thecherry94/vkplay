# Vulkan headers and the Slang compiler for Linux, at the versions the Vulkan
# SDK brings on Windows. When the SDK is updated there, these two move with it.
#
# Not the distribution's packages: those change with every update, and another
# slangc makes other shaders.
include(FetchContent)

FetchContent_Declare(VulkanHeaders
    GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers.git
    GIT_TAG ca4ece43971296ea761ab4d80425b2bdc142db71   # vulkan-sdk-1.4.370.0
    SYSTEM)
FetchContent_MakeAvailable(VulkanHeaders)   # defines Vulkan::Headers

if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    message(FATAL_ERROR "no slangc is pinned for ${CMAKE_SYSTEM_PROCESSOR}; add one in cmake/LinuxInputs.cmake")
endif()
# The build for older systems: the same compiler without LLVM, a third of the size.
FetchContent_Declare(slang
    URL https://github.com/shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-linux-x86_64-glibc-2.28.tar.gz
    URL_HASH SHA256=1027518f8cb6930142f5dd6323bb22151c6cf0faa24dd0cd83c80f3ee8522f42
    SOURCE_SUBDIR does-not-exist)
FetchContent_MakeAvailable(slang)
set(SLANGC ${slang_SOURCE_DIR}/bin/slangc CACHE FILEPATH "The Slang compiler" FORCE)
