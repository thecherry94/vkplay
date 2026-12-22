include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

# The path tracer's shader on the CPU. It is copied, because slangc looks for
# a module next to the importing file first and must find the stand-ins there.
set(cpu_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(cpu_sources ${CMAKE_SOURCE_DIR}/src/base/shaders/pathtrace.slang ${CMAKE_SOURCE_DIR}/src/base/shaders/pathfast.slang
    ${CMAKE_SOURCE_DIR}/src/base/shaders/path_surface.slang
    ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang
    ${CMAKE_CURRENT_SOURCE_DIR}/environment.slang)
add_custom_command(OUTPUT ${cpu_dir}/pathtrace.slang ${cpu_dir}/pathfast.slang ${cpu_dir}/path_surface.slang
        ${cpu_dir}/raytrace.slang ${cpu_dir}/environment.slang
    COMMAND ${CMAKE_COMMAND} -E make_directory ${cpu_dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${cpu_sources} ${cpu_dir}
    DEPENDS ${cpu_sources} VERBATIM)
add_executable(path_on_cpu path_on_cpu.cpp)
target_link_libraries(path_on_cpu PRIVATE vkplay_base)
vkplay_shader_on_cpu(path_on_cpu ${cpu_dir}/pathtrace.slang cs_trace)
vkplay_shader_on_cpu(path_on_cpu ${cpu_dir}/pathfast.slang cs_fast)
# The type exists on GPUs only; the stand-in never looks at it.
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/pathtrace_on_cpu.cpp ${CMAKE_CURRENT_BINARY_DIR}/pathfast_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")

# The same with the radiance cache: fill, resolve, paths, frame after frame,
# each on many threads at once.
add_custom_command(OUTPUT ${cpu_dir}/cachefill.slang
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/src/base/shaders/cachefill.slang ${cpu_dir}
    DEPENDS ${CMAKE_SOURCE_DIR}/src/base/shaders/cachefill.slang ${cpu_dir}/pathfast.slang VERBATIM)
add_executable(cache_on_cpu cache_on_cpu.cpp ${CMAKE_CURRENT_BINARY_DIR}/pathfast_on_cpu.cpp)
target_link_libraries(cache_on_cpu PRIVATE vkplay_base)
add_dependencies(cache_on_cpu path_on_cpu)      # whoever makes pathfast_on_cpu.cpp
vkplay_shader_on_cpu(cache_on_cpu ${cpu_dir}/cachefill.slang cs_fill cs_resolve cs_show_cells)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/cachefill_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
