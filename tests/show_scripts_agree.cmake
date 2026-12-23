# scripts/show.ps1 and scripts/show.sh open the same scenes with the same
# settings: every setting, camera and number of one is in the other.
#   cmake -DDIR=<repo>/scripts -P show_scripts_agree.cmake
foreach(ending ps1 sh)
    file(READ ${DIR}/show.${ending} text)
    string(REGEX REPLACE "(^|\n)#[^\n]*" "" text "${text}")
    # name=value, camera poses, sizes, files
    string(REGEX MATCHALL "[a-z_]+=[0-9.]+|-?[0-9.]+(,-?[0-9.]+)+|[0-9]+x[0-9]+|[a-z_]+\\.(gltf|hdr|txt)" found "${text}")
    list(SORT found)
    set(${ending} "${found}")
endforeach()
list(LENGTH sh count)
if(count LESS 15 OR NOT ps1 STREQUAL sh)
    message(FATAL_ERROR "show.ps1 and show.sh differ:\n  ps1: ${ps1}\n  sh:  ${sh}")
endif()
message("${count} settings, the same in both")
