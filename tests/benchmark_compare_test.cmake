# Tests scripts/benchmark-compare.cmake with made-up results.
file(MAKE_DIRECTORY ${DIR})
function(write name model ms)
    file(WRITE ${DIR}/${name}.json "{ \"gpu\": \"g\", \"build\": \"release\", \"scene\": \"model\", \"model\": \"${model}\",
  \"settings\": \"\", \"camera\": \"0\", \"width\": 1, \"height\": 1, \"passes\": [
    { \"name\": \"frame\", \"median_ms\": ${ms}, \"p95_ms\": 9.000000 } ] }")
endfunction()
write(base a.gltf 1.000000)
write(same a.gltf 1.100000)
write(slow a.gltf 1.200000)
write(other b.gltf 1.000000)
foreach(case "same;0" "slow;1" "other;1")
    list(GET case 0 name)
    list(GET case 1 expected)
    execute_process(COMMAND ${CMAKE_COMMAND} -DBASELINE=${DIR}/base.json -DRESULT=${DIR}/${name}.json
        -P ${CMAKE_CURRENT_LIST_DIR}/../scripts/benchmark-compare.cmake RESULT_VARIABLE code OUTPUT_QUIET ERROR_VARIABLE text)
    if(NOT code EQUAL expected)
        message(FATAL_ERROR "'${name}': expected exit code ${expected}, got ${code}\n${text}")
    endif()
endforeach()
message("comparison ok")
