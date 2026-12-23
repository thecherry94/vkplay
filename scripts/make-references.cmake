# Renders the committed references of the path tracer tests, on the CPU:
#   cmake [-DONLY=<scene>] [-DSAMPLES=<n>] [-DOUT=<dir>] [-DTHREADS=<n>] -P scripts/make-references.cmake
# About half an hour with 8 threads. Needs a release build
# (scripts/build.ps1 -Preset release). Run it when a reference scene, its
# pose or the reference tracer's results change; look at the pictures
# (reference png out.png a.pfm b.pfm ...) before committing them.
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR} DIRECTORY)
include(${root}/src/base/reference/scenes.cmake)
find_program(tool reference PATHS ${root}/build/release ${root}/build/linux-release NO_DEFAULT_PATH REQUIRED)
if(NOT OUT)
    set(OUT ${root}/tests/references)
endif()
if(SAMPLES)   # fewer, for a quick look
    set(REFERENCE_SAMPLES ${SAMPLES})
endif()
file(MAKE_DIRECTORY ${OUT})
if(NOT THREADS)
    cmake_host_system_information(RESULT THREADS QUERY NUMBER_OF_LOGICAL_CORES)
endif()
foreach(name ${REFERENCE_SCENES} ${REFERENCE_PLAIN_SCENES})
    if(ONLY AND NOT ONLY STREQUAL name)
        continue()
    endif()
    reference_scene(scene ${name})
    message("${name}")
    execute_process(COMMAND ${tool} render ${root}/assets/models/reference/${scene_file}.gltf ${scene_pose} ${OUT}/${name}
            --light ${scene_light} --threads ${THREADS} --size ${REFERENCE_SIZE} --samples ${REFERENCE_SAMPLES} ${scene_options}
        COMMAND_ERROR_IS_FATAL ANY)
endforeach()
