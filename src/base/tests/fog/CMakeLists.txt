include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

# The fog's shader on the CPU. It is copied, with all that follow rays or read
# textures, because slangc looks for a module next to the importing file first
# and must find the stand-in there.
set(fog_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(fog_sources ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang)
set(fog_copies ${fog_dir}/raytrace.slang)
foreach(name fog fog_lamps lights path_surface)
    list(APPEND fog_sources ${CMAKE_SOURCE_DIR}/src/base/shaders/${name}.slang)
    list(APPEND fog_copies ${fog_dir}/${name}.slang)
endforeach()
add_custom_command(OUTPUT ${fog_copies}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${fog_dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${fog_sources} ${fog_dir}
    DEPENDS ${fog_sources} VERBATIM)
add_executable(test_fog ../test_fog.cpp)
target_link_libraries(test_fog PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_fog ${fog_dir}/fog.slang cs_scatter cs_remember cs_blur cs_apply)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/fog_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME fog_on_cpu COMMAND test_fog)
set_tests_properties(fog_on_cpu PROPERTIES TIMEOUT 120)
