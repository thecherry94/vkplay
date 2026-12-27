include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

# The path tracer's shader on the CPU. It is copied, because slangc looks for
# a module next to the importing file first and must find the stand-ins there.
set(cpu_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(cpu_sources ${CMAKE_SOURCE_DIR}/src/base/shaders/pathtrace.slang ${CMAKE_SOURCE_DIR}/src/base/shaders/pathfast.slang
    ${CMAKE_SOURCE_DIR}/src/base/shaders/path_surface.slang ${CMAKE_SOURCE_DIR}/src/base/shaders/lights.slang
    ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang
    ${CMAKE_CURRENT_SOURCE_DIR}/environment.slang
    ${CMAKE_CURRENT_SOURCE_DIR}/moving_hits.slang)
add_custom_command(OUTPUT ${cpu_dir}/pathtrace.slang ${cpu_dir}/pathfast.slang ${cpu_dir}/path_surface.slang ${cpu_dir}/lights.slang
        ${cpu_dir}/raytrace.slang ${cpu_dir}/environment.slang ${cpu_dir}/moving_hits.slang
    COMMAND ${CMAKE_COMMAND} -E make_directory ${cpu_dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${cpu_sources} ${cpu_dir}
    DEPENDS ${cpu_sources} VERBATIM)
# Hits on objects that move, looked up in both ways.
add_executable(test_moving_hits test_moving_hits.cpp)
target_link_libraries(test_moving_hits PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_moving_hits ${CMAKE_SOURCE_DIR}/src/base/shaders/skin.slang cs_skin)
vkplay_shader_on_cpu(test_moving_hits ${cpu_dir}/moving_hits.slang cs_hits)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/moving_hits_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
add_test(NAME moving_hits COMMAND test_moving_hits ${CMAKE_SOURCE_DIR}/assets/models/test_scene.gltf)
# With something that bends: nothing is kept of it, and both ways still say the same.
add_test(NAME moving_hits_bent COMMAND test_moving_hits ${CMAKE_SOURCE_DIR}/assets/models/skin_scene.gltf)

add_executable(path_on_cpu path_on_cpu.cpp)
target_link_libraries(path_on_cpu PRIVATE vkplay_base)
vkplay_shader_on_cpu(path_on_cpu ${CMAKE_SOURCE_DIR}/src/base/shaders/skin.slang cs_skin)
vkplay_shader_on_cpu(path_on_cpu ${cpu_dir}/pathtrace.slang cs_trace)
vkplay_shader_on_cpu(path_on_cpu ${cpu_dir}/pathfast.slang cs_fast)
vkplay_shader_on_cpu(path_on_cpu ${CMAKE_SOURCE_DIR}/src/base/shaders/free_cells.slang cs_free_least cs_free_blocks cs_free_cells)
# The type exists on GPUs only; the stand-in never looks at it.
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/pathtrace_on_cpu.cpp ${CMAKE_CURRENT_BINARY_DIR}/pathfast_on_cpu.cpp PROPERTIES
    COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")

# The real-time path tracer and its denoiser in the same way, in a folder of
# its own: it uses the renderer's own environment.slang.
set(realtime_dir ${CMAKE_CURRENT_BINARY_DIR}/realtime_shaders)
set(realtime_sources ${CMAKE_CURRENT_SOURCE_DIR}/raytrace.slang ${CMAKE_CURRENT_SOURCE_DIR}/draw_gbuffer.slang)
foreach(name pathtrace path_surface lights realtime_frame realtime_paths clear_paths free_light realtime_compose denoise fog fog_lamps beams
        air_light steam rain drips rings_after ways mirror_image pane_sheets moving_shadows particles sparks flames)
    list(APPEND realtime_sources ${CMAKE_SOURCE_DIR}/src/base/shaders/${name}.slang)
endforeach()
set(realtime_copies "")
foreach(source ${realtime_sources})
    get_filename_component(name ${source} NAME)
    list(APPEND realtime_copies ${realtime_dir}/${name})
endforeach()
add_custom_command(OUTPUT ${realtime_copies}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${realtime_dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${realtime_sources} ${realtime_dir}
    DEPENDS ${realtime_sources} VERBATIM)
add_executable(realtime_on_cpu realtime_on_cpu.cpp)
target_link_libraries(realtime_on_cpu PRIVATE vkplay_base)
vkplay_shader_on_cpu(realtime_on_cpu ${CMAKE_SOURCE_DIR}/src/base/shaders/skin.slang cs_skin)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/draw_gbuffer.slang cs_gbuffer)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/realtime_paths.slang cs_paths cs_mirrors cs_find_panes cs_panes)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/clear_paths.slang cs_clear)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/free_light.slang cs_free_light)
vkplay_shader_on_cpu(realtime_on_cpu ${CMAKE_SOURCE_DIR}/src/base/shaders/free_cells.slang cs_free_least cs_free_blocks cs_free_cells)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/realtime_compose.slang cs_first_mirrors cs_shrink_mirrors cs_compose cs_lay_over)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/denoise.slang cs_accumulate cs_repair cs_filter cs_sun)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/moving_shadows.slang cs_shadow_tiles cs_shadow_ways cs_shadow_widen cs_shadow_remember
    cs_shadow_left cs_shadow_even cs_shadow_lay)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/fog.slang cs_scatter cs_remember cs_blur cs_apply)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/beams.slang cs_beams cs_beams_seen cs_beams_mix)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/steam.slang cs_steam_light cs_steam_remember cs_steam)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/rain.slang cs_rain_light cs_rain_rows cs_rain)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/rings_after.slang cs_rings_tiles cs_rings_look cs_rings_put)
vkplay_shader_on_cpu(realtime_on_cpu ${CMAKE_SOURCE_DIR}/src/base/shaders/pane_drops.slang cs_pane_tracks cs_pane_look cs_pane_put)
vkplay_shader_on_cpu(realtime_on_cpu ${realtime_dir}/particles.slang cs_sparks cs_particles)
foreach(name draw_gbuffer realtime_paths clear_paths free_light realtime_compose fog beams steam rain particles)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/${name}_on_cpu.cpp PROPERTIES
        COMPILE_DEFINITIONS "RaytracingAccelerationStructure=void*")
endforeach()
