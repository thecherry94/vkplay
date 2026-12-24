# Pictures of the dyer's court for looking at: every view of
# assets/models/showcase/poses.txt lit by real-time paths, and the same by
# the reference path tracer. Needs a release build. Writes
# build/realtime-pictures/<view>-<which>.png; runs one program at a time.
#
#   cmake -P scripts/realtime-pictures.cmake
#   cmake -DVIEWS="court;vat" -DSAMPLES=256 -P ...    some views, a quicker reference
#   cmake -DUPSCALER=2 -P ...                         DLSS instead of our own
#
# <which>: `one` is a single frame without a filter; `still` the 64th frame of
# a camera at rest; `moving` the 64th of one that walks sideways from there, 1 cm
# per frame; `reference` SAMPLES paths per pixel, which takes most of the time.
cmake_minimum_required(VERSION 3.25)
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
if(NOT EXE)
    set(EXE ${root}/build/linux-release/vkplay)
    if(CMAKE_HOST_WIN32)
        set(EXE ${root}/build/release/vkplay.exe)
    endif()
endif()
if(NOT EXISTS ${EXE})
    message(FATAL_ERROR "not found: ${EXE}")
endif()
if(NOT OUT)
    set(OUT ${root}/build/realtime-pictures)
endif()
if(NOT SAMPLES)
    set(SAMPLES 1024)
endif()
set(shrink --set upscaler=1 --set scale=0.5)
if(UPSCALER EQUAL 2)
    set(shrink --set upscaler=2 --set quality=3)
endif()
file(MAKE_DIRECTORY ${OUT})

function(picture name)
    message(STATUS "${name}")
    execute_process(
        COMMAND ${EXE} --model ${root}/assets/models/showcase/showcase.gltf --size 1920x1080 ${ARGN} --screenshot ${OUT}/${name}.png
        WORKING_DIRECTORY ${OUT} RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 300)
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "stopped: ${name} ended with ${code}\n${output}")
    endif()
endfunction()

file(STRINGS ${root}/assets/models/showcase/poses.txt lines REGEX "^[a-z]+ *\\|")
foreach(line ${lines})
    string(REGEX MATCH "^([a-z]+) *\\| *(.*)$" matched "${line}")
    set(view ${CMAKE_MATCH_1})
    separate_arguments(options UNIX_COMMAND "${CMAKE_MATCH_2}")
    list(APPEND options --set time=2)       # the waves of the pool stand still, or the reference would start again in every frame
    if(VIEWS AND NOT view IN_LIST VIEWS)
        continue()
    endif()
    picture(${view}-one ${options} --set renderer=2 --set denoise=0 --frames 1)
    picture(${view}-still ${options} --set renderer=2 ${shrink} --frames 64)
    picture(${view}-moving ${options} --set renderer=2 ${shrink} --frames 64 --path move:0.01,0,0)
    picture(${view}-reference ${options} --set renderer=1 --set samples=${SAMPLES})
endforeach()
message(STATUS "in ${OUT}")
