# What do things that move cost? (docs/book/06-moving-worlds) Needs a release
# build with make_motion_scene; about half a minute.
#
#   cmake -P scripts/measure-moving.cmake
#   cmake -DGPU=1 -DFRAMES=30 -P ...                   another GPU, fewer frames
#   cmake -DPRETEND=1 -P ...                           makes the scenes and says what would run; no GPU
#
# Crowds of 100, 400 and 1600 turning things, lit by real-time paths at 960x540,
# shown at 1920x1080. "moving" is the pass this is about: the top acceleration
# structure built anew, and the new places copied; the aim is 0.3 ms for a few
# hundred. One program at a time; stops at the first that fails. Close other
# programs that draw. Prints the median of each pass in milliseconds.
cmake_minimum_required(VERSION 3.25)
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
if(CMAKE_HOST_WIN32)
    set(ending .exe)
endif()
if(NOT BUILD)
    set(BUILD ${root}/build/release)
endif()
if(NOT OUT)
    set(OUT ${root}/build/measure-moving)
endif()
if(NOT FRAMES)
    set(FRAMES 200)
endif()
foreach(program vkplay make_motion_scene)
    if(NOT EXISTS ${BUILD}/${program}${ending})
        message(FATAL_ERROR "not found: ${BUILD}/${program}${ending}")
    endif()
endforeach()
set(more "")
if(DEFINED GPU)
    set(more --gpu ${GPU})
endif()

# <count>:<name>:<settings that differ>
set(cases "100:100 things:" "400:400 things:" "1600:1600 things:" "400:400 things, triangles in seven pieces:fast_triangles=0"
    "400:400 things, shadow rays only:renderer=0")
foreach(case ${cases})
    string(REGEX MATCH "^([0-9]+):([^:]*):(.*)$" matched "${case}")
    set(count ${CMAKE_MATCH_1})
    set(title ${CMAKE_MATCH_2})
    set(setting "")
    if(CMAKE_MATCH_3)
        set(setting --set ${CMAKE_MATCH_3})
    endif()
    set(dir ${OUT}/${count})
    if(NOT EXISTS ${dir}/crowd.gltf)
        file(MAKE_DIRECTORY ${dir})
        execute_process(COMMAND ${BUILD}/make_motion_scene${ending} ${dir} --crowd ${count} RESULT_VARIABLE code)
        if(NOT code EQUAL 0)
            message(FATAL_ERROR "no scene of ${count} things")
        endif()
    endif()
    string(MAKE_C_IDENTIFIER "${title}" file)
    set(file ${OUT}/${file}.json)
    file(REMOVE ${file})
    set(command ${BUILD}/vkplay${ending} --model ${dir}/crowd.gltf --camera 0,2.5,6.5,0,-25 --size 1920x1080 --frames ${FRAMES}
        --set renderer=2 --set upscaler=1 --set scale=0.5 ${setting} ${more} --benchmark ${file})
    if(PRETEND)
        string(JOIN " " command ${command})
        message(STATUS "${title}\n     ${command}")
        continue()
    endif()
    execute_process(COMMAND ${command} WORKING_DIRECTORY ${OUT} RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE output
        TIMEOUT 120)
    if(NOT code EQUAL 0 OR NOT EXISTS ${file})
        message(FATAL_ERROR "stopped: '${title}' ended with ${code}\n${output}")
    endif()
    file(READ ${file} json)
    string(JSON passes LENGTH "${json}" passes)
    math(EXPR last "${passes} - 1")
    set(line "")
    foreach(i RANGE ${last})
        string(JSON pass GET "${json}" passes ${i} name)
        string(JSON ms GET "${json}" passes ${i} median_ms)
        string(REGEX MATCH "^[0-9]+(\\.[0-9][0-9]?[0-9]?)?" ms "${ms}")
        string(APPEND line "  ${pass} ${ms}")
    endforeach()
    message(STATUS "${title}\n     ${line}")
endforeach()
