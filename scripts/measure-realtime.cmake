# What does each part of the real-time path-traced light cost? (book,
# "One path per pixel") Needs a release build; about a minute.
#
#   cmake -P scripts/measure-realtime.cmake
#   cmake -DUPSCALER=2 -P scripts/measure-realtime.cmake     DLSS instead of our own
#   cmake -DGPU=1 -DFRAMES=30 ...                            another GPU, fewer frames
#
# The dyer's court, seen by a camera in slow motion: lit at 960x540, shown at
# 1920x1080. One program at a time; stops at the first that fails. Close other
# programs that draw. Prints the median of each pass in milliseconds.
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
    set(OUT ${root}/build/measure-realtime)
endif()
if(NOT FRAMES)
    set(FRAMES 200)
endif()
set(shrink --set upscaler=1 --set scale=0.5)
if(UPSCALER EQUAL 2)
    set(shrink --set upscaler=2 --set quality=3)
endif()
if(DEFINED GPU)
    list(APPEND shrink --gpu ${GPU})
endif()
set(pose_court 4.2,1.65,3.75,50,-3)     # much sky and sun
set(pose_gallery -4.3,1.6,-3.7,-125,-4) # inside, light after several bounces

# <name>:<settings that differ from the defaults>
set(cases
    "gallery:as it is:"
    "court:as it is:"
    "court:two surfaces:rt_bounces=2"
    "court:six surfaces:rt_bounces=6"
    "court:sky rays from later surfaces:rt_later_sky=1"
    "court:no sky ray:rt_sky_ray=0"
    "court:no denoiser:denoise=0"
    "court:three filter passes:denoise_passes=3"
    "court:triangles in seven pieces:fast=0"
    "court:early roulette:fast_roulette=1"
    "court:shadow rays only:renderer=0")
file(MAKE_DIRECTORY ${OUT})
set(number 0)
foreach(case ${cases})
    string(REGEX MATCH "^([a-z]+):([^:]*):(.*)$" matched "${case}")
    set(pose ${pose_${CMAKE_MATCH_1}})
    set(title "${CMAKE_MATCH_1}, ${CMAKE_MATCH_2}")
    set(setting "")
    if(CMAKE_MATCH_3)
        set(setting --set ${CMAKE_MATCH_3})
    endif()
    math(EXPR number "${number} + 1")
    set(file ${OUT}/${number}.json)
    file(REMOVE ${file})
    execute_process(
        COMMAND ${EXE} --model ${root}/assets/models/showcase/showcase.gltf --camera ${pose} --path orbit:0.2,4 --size 1920x1080
                --frames ${FRAMES} --set renderer=2 --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53 ${shrink}
                ${setting} --benchmark ${file}
        WORKING_DIRECTORY ${OUT} RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 120)
    if(NOT code EQUAL 0 OR NOT EXISTS ${file})
        message(FATAL_ERROR "stopped: '${title}' ended with ${code}\n${output}")
    endif()
    file(READ ${file} json)
    string(JSON count LENGTH "${json}" passes)
    math(EXPR last "${count} - 1")
    set(line "")
    foreach(i RANGE ${last})
        string(JSON pass GET "${json}" passes ${i} name)
        string(JSON ms GET "${json}" passes ${i} median_ms)
        string(REGEX MATCH "^[0-9]+(\\.[0-9][0-9]?)?" ms "${ms}")
        string(APPEND line "  ${pass} ${ms}")
    endforeach()
    message(STATUS "${title}\n     ${line}")
endforeach()
