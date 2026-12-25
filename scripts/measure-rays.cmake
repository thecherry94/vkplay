# What does each of the faster ways to trace paths bring on this card?
# (base/fast_paths.h; book, "Faster paths")
#
#   cmake -P scripts/measure-rays.cmake
#   cmake -DREPEAT=1 -P scripts/measure-rays.cmake      half the time, less certain
#
# Needs a release build; Sponza is measured too if it was downloaded
# (scripts/fetch-models.cmake). Runs one program at a time, stops at the first
# that fails, and says at the end how long it took: a little over a minute on an RTX 3080, and
# three minutes the first time, when the driver had to compile the shaders.
#
# Inside a run the choices take turns from frame to frame (--set sweep=1), so
# they are measured under the same conditions. Micromaps are built when the
# model is loaded: they get runs of their own.
#
# What counts is the quickest frame of each choice. Whatever else uses the card
# meanwhile, be it only the desktop, makes frames slower and never faster, and
# more than half of them may be hit: then a median is wrong, a minimum is not.
# How far the two lie apart tells how busy the card was.
cmake_minimum_required(VERSION 3.25)
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)

if(NOT EXE)
    set(EXE ${root}/build/linux-release/vkplay)
    if(CMAKE_HOST_WIN32)
        set(EXE ${root}/build/release/vkplay.exe)
    endif()
endif()
if(NOT EXISTS "${EXE}")
    message(FATAL_ERROR "no program at '${EXE}': make a release build first")
endif()
if(NOT OUT)
    set(OUT ${root}/build/measure-rays)
endif()
if(NOT REPEAT)
    set(REPEAT 2)
endif()
if(NOT SIZE)
    set(SIZE 1280x720)
endif()
set(choices 11)                         # in kSweep, model_scene.cpp
set(turns 30)                           # frames of each
math(EXPR sweep_frames "${choices} * ${turns}")

# The court twice: choosing lamps is nearly half of its time, and changes what pays.
set(views court lampless lane)
set(court --model ${root}/assets/models/showcase/showcase.gltf --camera 4.2,1.65,3.75,50,-3
    --set sun_azimuth=62 --set sun_elevation=40 --set sun_size=0.53)
set(lampless ${court} --set lights=0)
set(lane --model ${root}/assets/models/night_alley/night_alley.gltf --environment ${root}/assets/models/night_alley/night_sky.hdr --camera 0.1,1.15,4.9,0,-4
    --set sun_strength=0)
# A git worktree has no downloads of its own; the main checkout does.
execute_process(COMMAND git -C ${root} rev-parse --path-format=absolute --git-common-dir OUTPUT_VARIABLE git
    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
foreach(place ${root} "${git}/..")
    set(sponza "${place}/assets/downloaded/Sponza/glTF/Sponza.gltf")
    if(EXISTS "${sponza}")
        set(views nave court lampless lane)
        set(nave --model ${sponza} --camera -8,1.7,0.3,-90,5)
        break()
    endif()
endforeach()

file(MAKE_DIRECTORY ${OUT})

# One run; every choice in it leaves its quickest frame, in microseconds, in
# t_<view>_<name>, unless an earlier run was quicker.
set(names "")
set(quick 0)
set(usual 0)
set(sweep --set sweep=1 --set fast_micromaps=0 --frames ${sweep_frames})
set(micromaps --set fast=1 --set fast_groups=1 --set fast_micromaps=1 --frames ${turns})
macro(measure view kind turn)
    set(file ${OUT}/${view}_${kind}_${turn}.json)
    file(REMOVE ${file})
    execute_process(COMMAND ${EXE} ${${view}} --size ${SIZE} --set renderer=1 ${${kind}} --benchmark ${file}
        WORKING_DIRECTORY ${OUT} RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 120)
    if(NOT code EQUAL 0 OR NOT EXISTS ${file})
        message(FATAL_ERROR "stopped: ${view}, ${kind} ended with ${code}\n${output}")
    endif()
    file(READ ${file} json)
    string(JSON count LENGTH "${json}" passes)
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        string(JSON name GET "${json}" passes ${i} name)
        if(name STREQUAL "paths")
            set(name "fast and micromaps")
        elseif(NOT name MATCHES "^(reference|fast|only)")
            continue()
        endif()
        microseconds(least "${json}" ${i} min_ms)
        microseconds(median "${json}" ${i} median_ms)
        math(EXPR quick "${quick} + ${least}")
        math(EXPR usual "${usual} + ${median}")
        list(APPEND names ${name})
        set(key "t_${view}_${name}")
        if(NOT DEFINED "${key}" OR least LESS "${${key}}")
            set("${key}" ${least})
        endif()
    endforeach()
endmacro()
# CMake has whole numbers only.
function(microseconds out json pass key)
    string(JSON ms GET "${json}" passes ${pass} ${key})
    string(REGEX MATCH "^([0-9]+)\\.?([0-9]*)" ms "${ms}")
    string(SUBSTRING "${CMAKE_MATCH_2}000" 0 3 thousandths)
    math(EXPR us "${CMAKE_MATCH_1} * 1000 + 1${thousandths} - 1000")
    set(${out} ${us} PARENT_SCOPE)
endfunction()

string(TIMESTAMP start "%s")
foreach(turn RANGE 1 ${REPEAT})
    foreach(kind sweep micromaps)
        foreach(view ${views})
            measure(${view} ${kind} ${turn})
        endforeach()
    endforeach()
endforeach()
string(TIMESTAMP end "%s")
list(REMOVE_DUPLICATES names)
if(NOT names)
    message(FATAL_ERROR "no choices in the results: is this program built from the right source?")
endif()

function(cell out text width)
    string(LENGTH "${text}" length)
    foreach(i RANGE ${length} ${width})
        set(text " ${text}")
    endforeach()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()
function(share out us base)
    set(${out} "?" PARENT_SCOPE)
    if(base GREATER 0)
        math(EXPR percent "(${us} * 100 + ${base} / 2) / ${base}")
        set(${out} "${percent}%" PARENT_SCOPE)
    endif()
endfunction()

message("GPU time of one sample per pixel at ${SIZE}, quickest frame, in microseconds and in per cent of the reference")
cell(line "" 26)
foreach(view ${views})
    cell(text "${view}" 16)
    string(APPEND line "${text}")
endforeach()
message("${line}")
foreach(name ${names})
    cell(line "${name}" 26)
    foreach(view ${views})
        share(percent "${t_${view}_${name}}" "${t_${view}_reference}")
        cell(text "${t_${view}_${name}} ${percent}" 16)
        string(APPEND line "${text}")
    endforeach()
    message("${line}")
endforeach()

# For a day the program took the slow shader wherever there was glass or water, and this script compared it with itself.
foreach(view ${views})
    math(EXPR nearly "${t_${view}_reference} * 95 / 100")
    if(t_${view}_fast GREATER nearly)
        message("In ${view} all parts together save less than 5 %. Are they used there at all? (pathtracer_draw)")
    endif()
endforeach()

message("\nTime with a part, in per cent of the time without it (less than 100%: it is worth having)")
foreach(name ${names})
    if(name MATCHES "^fast without (.*)")
        set(feature "${CMAKE_MATCH_1}")
        set(with fast)
        set(without ${name})
    elseif(name STREQUAL "fast and micromaps")
        set(feature micromaps)
        set(with ${name})
        set(without fast)
    else()
        continue()
    endif()
    cell(line "${feature}" 26)
    foreach(view ${views})
        share(percent "${t_${view}_${with}}" "${t_${view}_${without}}")
        cell(text "${percent}" 16)
        string(APPEND line "${text}")
    endforeach()
    message("${line}")
endforeach()
message("Early roulette is not part of fast. It doubles the noise in Sponza and adds 43 % in the court: compare fast with roulette against fast, times that.")

math(EXPR took "${end} - ${start}")
math(EXPR above "(${usual} - ${quick}) * 100 / ${quick}")
message("\nTook ${took} seconds. The median frame was ${above} % slower than the quickest.")
if(above GREATER 15)
    message("That is much: something else used the card. Differences of a few per cent mean nothing now; close it and measure again.")
endif()
