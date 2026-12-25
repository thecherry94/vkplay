# What do things that move cost? (book, "The past of moving things") Needs a release
# build with make_motion_scene; about half a minute.
#
#   cmake -P scripts/measure-moving.cmake
#   cmake -DGPU=1 -DFRAMES=30 -P ...                   another GPU, fewer frames
#   cmake -DPRETEND=1 -P ...                           makes the scenes and says what would run; no GPU
#
#   cmake -DSKINS=1 -P ...                             instead: figures of 4900 triangles, bent by joints
#
#   cmake -DBEFORE=<build folder> -P ...               also the night lane, where nothing moves, with
#                                                      an older program and this one, in turns
#
# Crowds of 20 to 1600 turning things, lit by real-time paths at 960x540, shown
# at 1920x1080. "moving" is the pass this is about: the top acceleration
# structure built anew, and the new places copied; the aim is 0.3 ms for a few
# hundred. What movement costs in all other passes shows beside "standing
# still": the same things in the middle of their way, in a file without
# animation. One program at a time; stops at the first that fails. Close other
# programs that draw. Prints the median of each pass in milliseconds.
cmake_minimum_required(VERSION 3.25)
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(built linux-release)
if(CMAKE_HOST_WIN32)
    set(built release)
    set(ending .exe)
endif()
if(NOT BUILD)
    set(BUILD ${root}/build/${built})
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

# Runs one case and prints it: measure(<title> <folder of the program> <arguments...>).
function(measure title build)
    string(MAKE_C_IDENTIFIER "${title}" file)
    set(file ${OUT}/${file}.json)
    file(REMOVE ${file})
    set(command ${build}/vkplay${ending} ${ARGN} --size 1920x1080 --frames ${FRAMES} --set renderer=2 ${more} --benchmark ${file})
    if(PRETEND)
        string(JOIN " " command ${command})
        message(STATUS "${title}\n     ${command}")
        return()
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
endfunction()

file(MAKE_DIRECTORY ${OUT})
set(ours --set upscaler=1 --set scale=0.5)
set(reconstruction --set upscaler=3 --set quality=3)

# <count>[-still]:<name>:<which upscaler>
set(cases "20-still:20 things standing still:ours" "20:20 things:ours" "20-still:20 things standing still, again:ours"
    "20:20 things, again:ours" "20-still:20 things standing still, Ray Reconstruction:reconstruction"
    "20:20 things, Ray Reconstruction:reconstruction" "100:100 things:ours" "400-still:400 things standing still:ours"
    "400:400 things:ours" "1600:1600 things:ours")
# With SKINS: "skins" bends the vertices, "bent structures" refits or builds
# their structures. What rays lose to structures that were only refitted shows
# in "paths": never built anew, every 30 refits, always, and standing still.
if(SKINS)
    set(cases "")
    foreach(count 1 10 50)
        list(APPEND cases "${count}-still:${count} figures standing still:ours")
        foreach(refits 0 30 1)
            list(APPEND cases "${count}:${count} figures, refits=${refits}:ours")
        endforeach()
    endforeach()
    list(APPEND cases "10-still:10 figures standing still, Ray Reconstruction:reconstruction" "10:10 figures, refits=30, Ray Reconstruction:reconstruction")
endif()
foreach(case IN LISTS cases)
    string(REGEX MATCH "^([0-9]+)([-a-z]*):([^:]*):(.*)$" matched "${case}")
    set(count ${CMAKE_MATCH_1})
    set(dir ${OUT}/${count}${CMAKE_MATCH_2})
    set(title ${CMAKE_MATCH_3})
    set(settings ${${CMAKE_MATCH_4}})
    set(kind crowd)
    if(SKINS)
        set(kind figures)
        if(title MATCHES "refits=([0-9]+)")
            list(APPEND settings --set refits=${CMAKE_MATCH_1})
        endif()
    endif()
    set(still "")
    if(dir MATCHES "-still$")
        set(still --still)
    endif()
    file(MAKE_DIRECTORY ${dir})
    execute_process(COMMAND ${BUILD}/make_motion_scene${ending} ${dir} --${kind} ${count} ${still} RESULT_VARIABLE code)
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "no scene of ${count} things")
    endif()
    measure("${title}" ${BUILD} --model ${dir}/${kind}.gltf --camera 0,2.5,6.5,0,-25 ${settings})
endforeach()

if(BEFORE)
    set(lane ${root}/assets/models/night_alley)
    set(scene --model ${lane}/night_alley.gltf --environment ${lane}/night_sky.hdr --camera 0.1,1.15,4.9,0,-4 --set sun_strength=0
        --set exposure=1.3 ${reconstruction})
    foreach(turn 1 2 3)
        measure("the lane, before, ${turn}" ${BEFORE} ${scene})
        measure("the lane, now, ${turn}" ${BUILD} ${scene})
    endforeach()
endif()
