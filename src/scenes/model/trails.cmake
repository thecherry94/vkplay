# Do things that move leave trails? Started by the tests trails_* (see
# moving_tests.cmake), or by hand:
#   cmake -DPROGRAM=<vkplay or realtime_on_cpu> -DCHECK=<check_trails> -DMODEL=<file.gltf> -DPOSE=<x,y,z,yaw,pitch>
#         -DSIZE=640x360 -DALL=<per cent> -DTILE=<per cent> -DOUT=<folder>
#         [-DSETTINGS="renderer=2 upscaler=3"] [-DOPTIONS="--environment sky.hdr"] [-DMISTAKES="105"] [-DSETS=3]
#         [-DSPEED=4] [-DFROM=<whole seconds>] [-DLATE=<frames>] [-DMASK=<mask.png>] -P trails.cmake
# Films 46 frames with everything SPEED times as fast as usual, beginning at the
# moment FROM (0), and holds the last moment and one 15 frames earlier still for
# as long.
# With each mistake (--set break=N) there must be a trail. Leaves <OUT>/map.png
# to look at: film, held still, four times the difference.
cmake_minimum_required(VERSION 3.25)
if(NOT SETS)
    set(SETS 3)
endif()
if(NOT SPEED)
    set(SPEED 4)
endif()
if(NOT LATE)
    set(LATE 0)
endif()
if(NOT FROM)
    set(FROM 0)
endif()
math(EXPR now "1000 * ${FROM} + 750 * ${SPEED}")        # milliseconds: frame 45 and frame 30
math(EXPR then "1000 * ${FROM} + 500 * ${SPEED}")
separate_arguments(settings UNIX_COMMAND "${SETTINGS}")
separate_arguments(options UNIX_COMMAND "${OPTIONS}")
list(TRANSFORM settings PREPEND "--set;")
separate_arguments(mistakes UNIX_COMMAND "${MISTAKES}")
set(ENV{DISABLE_VULKAN_OBS_CAPTURE} 1)
file(MAKE_DIRECTORY ${OUT})
if(PROGRAM MATCHES "vkplay[^/]*$")
    set(program ${PROGRAM} --model ${MODEL} --camera ${POSE} --validate)
    set(picture --screenshot)
    if(FROM)
        set(running --set time=${FROM} --set time=-1@1)     # held in the first frame, then the clock goes on from there
    endif()
else()
    set(program ${PROGRAM} ${MODEL} ${POSE})
    set(picture --out)
    set(running --set from=${FROM})
endif()

function(film name)
    execute_process(COMMAND ${program} --size ${SIZE} --frames 46 ${options} ${settings} ${ARGN} ${picture} ${OUT}/${name}.png
        WORKING_DIRECTORY ${OUT} RESULT_VARIABLE code OUTPUT_VARIABLE said ERROR_VARIABLE said)
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "${name}: exit code ${code}\n${said}")
    endif()
endfunction()

# trails(<name of the films> <out variable: does the checker find it right?>)
function(trails film out)
    execute_process(COMMAND ${CHECK} ${OUT}/${film} ${OUT}/still ${OUT}/old ${SETS} ${ALL} ${TILE} ${LATE} ${OUT}/map_${film}.png ${MASK} RESULT_VARIABLE code OUTPUT_VARIABLE said)
    message("${film}: ${said}")
    if(NOT said MATCHES "trails (ok|WRONG)")
        message(FATAL_ERROR "the checker has no answer (${code})")
    endif()
    set(${out} ${CMAKE_MATCH_1} PARENT_SCOPE)
endfunction()

foreach(i RANGE 1 ${SETS})
    math(EXPR seed "10 * ${i}")
    math(EXPR seed_still "${seed} + 1")
    math(EXPR seed_old "${seed} + 2")
    film(still${i} --set seed=${seed_still} --set time=${now}e-3)
    film(old${i} --set seed=${seed_old} --set time=${then}e-3)
    foreach(mistake 0 ${mistakes})
        film(film_${mistake}_${i} --set seed=${seed} ${running} --set animate=${SPEED} --set break=${mistake})
    endforeach()
endforeach()
set(wrong "")
foreach(mistake 0 ${mistakes})
    trails(film_${mistake}_ found)
    if((mistake AND found STREQUAL "ok") OR (NOT mistake AND NOT found STREQUAL "ok"))
        list(APPEND wrong ${mistake})
    endif()
endforeach()
if(NOT wrong STREQUAL "")
    message(FATAL_ERROR "not as it should be: ${wrong} (0: the right film; else: a mistake nobody noticed)")
endif()
