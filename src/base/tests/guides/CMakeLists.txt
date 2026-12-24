# The guides on the CPU. Copied beside the stand-in for the rays, as in ../fog.
set(guides_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(guides_sources ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang)
set(guides_copies ${guides_dir}/raytrace.slang)
foreach(name guides ways)
    list(APPEND guides_sources ${CMAKE_SOURCE_DIR}/src/base/shaders/${name}.slang)
    list(APPEND guides_copies ${guides_dir}/${name}.slang)
endforeach()
add_custom_command(OUTPUT ${guides_copies}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${guides_dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${guides_sources} ${guides_dir}
    DEPENDS ${guides_sources} VERBATIM)
add_executable(test_mirror_guides test_mirror_guides.cpp)
target_link_libraries(test_mirror_guides PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_mirror_guides ${guides_dir}/guides.slang cs_through_mirrors)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/guides_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME mirror_guides_on_cpu COMMAND test_mirror_guides)
