include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

# The shaders of fog and steam on the CPU. They are copied, with all that follow rays or read
# textures, because slangc looks for a module next to the importing file first
# and must find the stand-in there.
set(fog_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(fog_sources ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang)
set(fog_copies ${fog_dir}/raytrace.slang)
foreach(name fog fog_lamps beams air_light steam rain drips lights path_surface)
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
vkplay_shader_on_cpu(test_fog ${fog_dir}/beams.slang cs_beams cs_beams_seen cs_beams_mix)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/fog_on_cpu.cpp ${CMAKE_CURRENT_BINARY_DIR}/beams_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME fog_on_cpu COMMAND test_fog)
set_tests_properties(fog_on_cpu PROPERTIES TIMEOUT 300)       # 41 s alone, three times that beside five others

# Beams of lamps that come and go.
add_executable(test_beams ../test_beams.cpp)
target_link_libraries(test_beams PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_beams ${fog_dir}/fog.slang cs_scatter cs_remember cs_blur cs_apply)
vkplay_shader_on_cpu(test_beams ${fog_dir}/beams.slang cs_beams cs_beams_seen cs_beams_mix)
vkplay_shader_on_cpu(test_beams ${CMAKE_SOURCE_DIR}/src/base/shaders/free_cells.slang cs_free_least cs_free_blocks cs_free_cells)
add_test(NAME beams_on_cpu COMMAND test_beams)
set_tests_properties(beams_on_cpu PROPERTIES TIMEOUT 200)

add_executable(test_steam ../test_steam.cpp)
target_link_libraries(test_steam PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_steam ${fog_dir}/fog.slang cs_scatter cs_remember cs_blur cs_apply)
vkplay_shader_on_cpu(test_steam ${fog_dir}/beams.slang cs_beams cs_beams_seen cs_beams_mix)
vkplay_shader_on_cpu(test_steam ${fog_dir}/steam.slang cs_steam_light cs_steam_remember cs_steam)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/steam_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME steam_on_cpu COMMAND test_steam)
set_tests_properties(steam_on_cpu PROPERTIES TIMEOUT 200)

add_executable(test_rain ../test_rain.cpp)
target_link_libraries(test_rain PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_rain ${fog_dir}/fog.slang cs_scatter cs_remember cs_blur cs_apply)
vkplay_shader_on_cpu(test_rain ${fog_dir}/beams.slang cs_beams cs_beams_seen cs_beams_mix)
vkplay_shader_on_cpu(test_rain ${fog_dir}/rain.slang cs_rain_light cs_rain_rows cs_rain)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/rain_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME rain_on_cpu COMMAND test_rain)
set_tests_properties(rain_on_cpu PROPERTIES TIMEOUT 200)

# The rings are a function of the surfaces; a small shader asks for them.
add_executable(test_rain_rings ../test_rain_rings.cpp)
target_link_libraries(test_rain_rings PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_rain_rings ${CMAKE_CURRENT_SOURCE_DIR}/rings_probe.slang cs_rings)
vkplay_shader_on_cpu(test_rain_rings ${CMAKE_SOURCE_DIR}/src/base/shaders/rings_after.slang cs_rings_tiles cs_rings_look cs_rings_put)
add_test(NAME rain_rings_on_cpu COMMAND test_rain_rings)

# Wet surfaces are a function, too.
add_executable(test_wet ../test_wet.cpp)
target_link_libraries(test_wet PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_wet ${CMAKE_CURRENT_SOURCE_DIR}/wet_probe.slang cs_wet)
add_test(NAME wet_on_cpu COMMAND test_wet)

# Drops on window panes: where they are, and what one sees in them.
add_executable(test_pane_drops ../test_pane_drops.cpp)
target_link_libraries(test_pane_drops PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_pane_drops ${CMAKE_CURRENT_SOURCE_DIR}/pane_probe.slang cs_probe_tracks cs_pane_water)
vkplay_shader_on_cpu(test_pane_drops ${CMAKE_SOURCE_DIR}/src/base/shaders/pane_drops.slang cs_pane_tracks cs_pane_look cs_pane_put)
add_test(NAME pane_drops_on_cpu COMMAND test_pane_drops)
