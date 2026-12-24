include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

# Fire and sparks on the CPU. The shaders are copied, because slangc looks for a module next to
# the importing file first and must find the stand-in for raytrace.slang there.
set(dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(sources ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang ${CMAKE_CURRENT_SOURCE_DIR}/flames_probe.slang)
set(copies ${dir}/raytrace.slang ${dir}/flames_probe.slang)
foreach(name particles sparks flames)
    list(APPEND sources ${CMAKE_SOURCE_DIR}/src/base/shaders/${name}.slang)
    list(APPEND copies ${dir}/${name}.slang)
endforeach()
add_custom_command(OUTPUT ${copies}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${sources} ${dir}
    DEPENDS ${sources} VERBATIM)
add_executable(test_particles ../test_particles.cpp)
target_link_libraries(test_particles PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_particles ${dir}/particles.slang cs_sparks)
vkplay_shader_on_cpu(test_particles ${dir}/flames_probe.slang cs_flames cs_shown)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/particles_on_cpu.cpp ${CMAKE_CURRENT_BINARY_DIR}/flames_probe_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME particles_on_cpu COMMAND test_particles)
set_tests_properties(particles_on_cpu PROPERTIES TIMEOUT 200)
