# NVIDIA DLSS (Super Resolution), optional.
#
# Downloads the few files needed from NVIDIA's public repository, at a pinned
# version and with checksums: five headers, the NGX library to link with, and
# the DLSS library that is loaded at run time. 63 MB on Windows, 60 MB on
# Linux; the whole repository has over a gigabyte. Nothing of it is committed.
#
# Defines the target `dlss_sdk`. With DLSS it carries the include folder, the
# library and VKPLAY_HAS_DLSS=1; without it only VKPLAY_HAS_DLSS=0, and the
# program says so when asked for DLSS. A failed download is a warning, never
# an error.
option(VKPLAY_DLSS "Build with NVIDIA DLSS (downloads about 63 MB once)" ON)

set(DLSS_VERSION 310.9.16)
# Outside the preset's folder: debug and release share it, and -Clean keeps it.
set(VKPLAY_DLSS_DIR "${CMAKE_SOURCE_DIR}/build/dlss-sdk-${DLSS_VERSION}" CACHE PATH
    "Where the DLSS files are kept; may be shared between checkouts")

add_library(dlss_sdk INTERFACE)

# Fetches one file unless it is already there and intact. Sets dlss_problem in
# the caller when that fails.
function(dlss_fetch remote sha256)
    get_filename_component(name ${remote} NAME)
    set(file "${VKPLAY_DLSS_DIR}/${name}")
    if(EXISTS "${file}")
        file(SHA256 "${file}" found)
        if(found STREQUAL sha256)
            return()
        endif()
    endif()
    message(STATUS "DLSS: downloading ${name}")
    # Under another name first: a second build may be looking at the same folder.
    string(RANDOM LENGTH 8 suffix)
    set(part "${file}.${suffix}.part")
    file(DOWNLOAD "https://raw.githubusercontent.com/NVIDIA/DLSS/v${DLSS_VERSION}/${remote}" "${part}"
        STATUS status INACTIVITY_TIMEOUT 30 TIMEOUT 600 TLS_VERIFY ON)
    list(GET status 0 code)
    list(GET status 1 text)
    if(NOT code EQUAL 0)
        file(REMOVE "${part}")
        set(dlss_problem "cannot download ${remote}: ${text}" PARENT_SCOPE)
        return()
    endif()
    file(SHA256 "${part}" found)
    if(NOT found STREQUAL sha256)
        file(REMOVE "${part}")
        set(dlss_problem "${remote} is not the expected file (SHA-256 ${found})" PARENT_SCOPE)
        return()
    endif()
    file(RENAME "${part}" "${file}")
endfunction()

set(dlss_problem "")
if(NOT VKPLAY_DLSS)
    set(dlss_problem "switched off (VKPLAY_DLSS)")
elseif(WIN32 AND MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$")
    # The library has to match the C++ runtime: /MDd in debug builds, /MD otherwise.
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(dlss_link lib/Windows_x86_64/x64/nvsdk_ngx_d_dbg.lib)
        set(dlss_link_hash 3f804d50b0323baa2c4976c4c94e2454c4a3f9c6c04e7d1f2302392d5add0009)
    else()
        set(dlss_link lib/Windows_x86_64/x64/nvsdk_ngx_d.lib)
        set(dlss_link_hash bc43df9ec032004fde681d3e3afd01cde239e03a0125b822e88674c84287f99c)
    endif()
    # The release library: the one from dev/ writes on the picture.
    set(dlss_runtime lib/Windows_x86_64/rel/nvngx_dlss.dll)
    set(dlss_runtime_hash d00b5b0ab29c3ca101b70c3a5ecb3a01b7ef33766a3383a28a18623083e6123e)
    set(dlss_system_libs "")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$")
    set(dlss_link lib/Linux_x86_64/libnvsdk_ngx.a)
    set(dlss_link_hash d3c50bb0d9624fc35e502a8e929b8fc1e2b505017ebdb84c0d5b627e11a235df)
    set(dlss_runtime lib/Linux_x86_64/rel/libnvidia-ngx-dlss.so.${DLSS_VERSION})
    set(dlss_runtime_hash 30982c937afed85c96b8d313323de9a650a2eec6de1bb0f714b21750f4ce98f6)
    set(dlss_system_libs ${CMAKE_DL_LIBS})
else()
    set(dlss_problem "not offered for this platform")
endif()

if(NOT dlss_problem)
    foreach(entry
            "include/nvsdk_ngx_vk.h 2d364ce7132881eb669e9498fd570d74cba563b1fbebc82c235f8e1ad2dd8b6d"
            "include/nvsdk_ngx_defs.h ea23f33497cd274860d1c25a97644fce807dcb0037c594547203343103fad03e"
            "include/nvsdk_ngx_defs_vk.h 0a24d0861ace7d6b9362a67b7f08bea1b33ea123c5ce730b19133de8a891d031"
            "include/nvsdk_ngx_params.h 943bc8cc5cdae03b6303016fbad3183636f2335ae27a2d18776798c3b4efabbc"
            "include/nvsdk_ngx_helpers_vk.h c192bff72138f12f770db48e12c1d8f712dfc81ea0e8e055ebb27d8dd1b31623"
            "${dlss_link} ${dlss_link_hash}"
            "${dlss_runtime} ${dlss_runtime_hash}")
        separate_arguments(entry)
        if(NOT dlss_problem)
            dlss_fetch(${entry})
        endif()
    endforeach()
endif()

if(dlss_problem)
    if(VKPLAY_DLSS)
        message(WARNING "Building without DLSS: ${dlss_problem}")
    else()
        message(STATUS "Building without DLSS: ${dlss_problem}")
    endif()
    target_compile_definitions(dlss_sdk INTERFACE VKPLAY_HAS_DLSS=0)
else()
    message(STATUS "DLSS ${DLSS_VERSION}: ${VKPLAY_DLSS_DIR}")
    get_filename_component(dlss_link_name ${dlss_link} NAME)
    get_filename_component(dlss_runtime_name ${dlss_runtime} NAME)
    target_include_directories(dlss_sdk SYSTEM INTERFACE ${VKPLAY_DLSS_DIR})
    target_link_libraries(dlss_sdk INTERFACE ${VKPLAY_DLSS_DIR}/${dlss_link_name} ${dlss_system_libs})
    target_compile_definitions(dlss_sdk INTERFACE VKPLAY_HAS_DLSS=1 VKPLAY_DLSS_FILE="${dlss_runtime_name}")
    # Next to the executables, unchanged: the driver checks NVIDIA's signature on it.
    file(COPY_FILE ${VKPLAY_DLSS_DIR}/${dlss_runtime_name} ${CMAKE_BINARY_DIR}/${dlss_runtime_name} ONLY_IF_DIFFERENT)
endif()
