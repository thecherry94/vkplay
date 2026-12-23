# cmake -DPROGRAM=<vkplay> -DARGS="..." -DOUT=<folder> -P every_gpu.cmake
# A picture on every GPU of this machine. The other tests use the one that is
# picked by default. All pipelines are made at every start, so a shader that
# another GPU's compiler cannot digest ends the program there, whatever is drawn.
execute_process(COMMAND ${PROGRAM} --list-gpus OUTPUT_VARIABLE list ERROR_VARIABLE errors RESULT_VARIABLE code)
string(REGEX MATCHALL "GPU [0-9]+:[^\n]*" gpus "${list}${errors}")
if(NOT code EQUAL 0 OR NOT gpus)
    message(FATAL_ERROR "no list of GPUs (exit code ${code}):\n${list}${errors}")
endif()
file(MAKE_DIRECTORY ${OUT})
separate_arguments(ARGS UNIX_COMMAND "${ARGS}")
foreach(gpu ${gpus})
    string(REGEX MATCH "GPU ([0-9]+)" unused "${gpu}")
    set(number ${CMAKE_MATCH_1})
    execute_process(COMMAND ${PROGRAM} --gpu ${number} ${ARGS} --screenshot ${OUT}/gpu_${number}.png WORKING_DIRECTORY ${OUT}
                    OUTPUT_VARIABLE said ERROR_VARIABLE said RESULT_VARIABLE code)
    message(STATUS "${gpu}: exit code ${code}")
    if(NOT code EQUAL 0)
        message(SEND_ERROR "${said}")
    endif()
endforeach()
