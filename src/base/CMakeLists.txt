# The foundation. Knows nothing about any particular scene.
add_library(vkplay_base STATIC
    accel.cpp
    accel_plan.cpp
    animation.cpp
    app.cpp
    assets.cpp
    auto_exposure.cpp
    benchmark.cpp
    bloom.cpp
    buffer.cpp
    camera.cpp
    camera_path.cpp
    compact_triangles.cpp
    compute.cpp
    compute_images.cpp
    denoiser.cpp
    display_image.cpp
    environment.cpp
    dlss.cpp
    dlss_rr.cpp
    fast_paths.cpp
    fog.cpp
    frustum.cpp
    gbuffer.cpp
    gpu.cpp
    gpu_timers.cpp
    guides.cpp
    hdr_readback.cpp
    headless.cpp
    image.cpp
    image_io.cpp
    light_list.cpp
    load_warnings.cpp
    log.cpp
    mesh_data.cpp
    mesh_gpu.cpp
    model.cpp
    model_data.cpp
    motion.cpp
    moving.cpp
    skin.cpp
    skinning.cpp
    night_sky.cpp
    ngx.cpp
    opacity.cpp
    options.cpp
    pathtracer.cpp
    pfm.cpp
    pipeline.cpp
    platform.cpp
    presenter.cpp
    radiance_cache.cpp
    rain.cpp
    rain_map.cpp
    realtime_paths.cpp
    selftest.cpp
    shader.cpp
    steam.cpp
    swapchain.cpp
    taa.cpp
    texture_bake.cpp
    texture_cache.cpp
    texture_image.cpp
    texture_table.cpp
    tangents.cpp
    tonemap.cpp
    ui.cpp
    upload.cpp
    upload_plan.cpp
    upscaler.cpp
    vk_util.cpp
    vertex_pack.cpp
    vma_impl.cpp
)
# Includes are written from src/: "base/gpu.h", "scenes/scenes.h".
target_include_directories(vkplay_base PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_compile_definitions(vkplay_base PUBLIC
    VK_NO_PROTOTYPES                   # all Vulkan calls go through volk
    GLFW_INCLUDE_NONE                  # GLFW must not pull in its own GL/Vulkan headers
    VMA_STATIC_VULKAN_FUNCTIONS=0      # VMA gets its function pointers from volk
    VMA_DYNAMIC_VULKAN_FUNCTIONS=0
    # Last place assets are looked for, so a fresh build runs without copying.
    VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets"
    VKPLAY_TEXTURE_CACHE="${VKPLAY_TEXTURE_CACHE}")
target_link_libraries(vkplay_base
    PUBLIC vkplay_warnings volk glfw glm::glm GPUOpen::VulkanMemoryAllocator imgui
    PRIVATE stb cgltf mikktspace bc7enc dlss_sdk)

add_executable(test_options tests/test_options.cpp)
target_link_libraries(test_options PRIVATE vkplay_base)
add_test(NAME options COMMAND test_options)

add_executable(test_image_io tests/test_image_io.cpp)
target_link_libraries(test_image_io PRIVATE vkplay_base)
add_test(NAME image_io COMMAND test_image_io)

add_executable(test_camera tests/test_camera.cpp)
target_link_libraries(test_camera PRIVATE vkplay_base)
add_test(NAME camera COMMAND test_camera)

add_executable(test_camera_path tests/test_camera_path.cpp)
target_link_libraries(test_camera_path PRIVATE vkplay_base)
add_test(NAME camera_path COMMAND test_camera_path)

add_executable(test_benchmark tests/test_benchmark.cpp)
target_link_libraries(test_benchmark PRIVATE vkplay_base)
add_test(NAME benchmark_statistics COMMAND test_benchmark)

add_executable(test_mesh tests/test_mesh.cpp)
target_link_libraries(test_mesh PRIVATE vkplay_base)
add_test(NAME mesh COMMAND test_mesh)

add_executable(test_upscaler tests/test_upscaler.cpp)
target_link_libraries(test_upscaler PRIVATE vkplay_base)
add_test(NAME upscaler_conventions COMMAND test_upscaler)

add_executable(test_frustum tests/test_frustum.cpp)
target_link_libraries(test_frustum PRIVATE vkplay_base)
add_test(NAME view_culling COMMAND test_frustum)

add_executable(test_model_data tests/test_model_data.cpp)
target_link_libraries(test_model_data PRIVATE vkplay_base)
add_test(NAME model_loader COMMAND test_model_data ${TEST_OUT}/runs/model_loader)

add_executable(test_model_features tests/test_model_features.cpp)
target_link_libraries(test_model_features PRIVATE vkplay_base)
add_test(NAME model_features COMMAND test_model_features ${TEST_OUT}/runs/model_features)
set_tests_properties(model_features PROPERTIES TIMEOUT 120)

add_executable(test_animation tests/test_animation.cpp)
target_link_libraries(test_animation PRIVATE vkplay_base)
add_test(NAME animation COMMAND test_animation ${TEST_OUT}/runs/animation)

add_executable(test_vertex_pack tests/test_vertex_pack.cpp)
target_link_libraries(test_vertex_pack PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_vertex_pack tests/test_scene_data_probe.slang read_scene)
add_test(NAME vertex_pack COMMAND test_vertex_pack)

add_executable(test_texture_bake tests/test_texture_bake.cpp)
target_link_libraries(test_texture_bake PRIVATE vkplay_base)
add_test(NAME texture_bake COMMAND test_texture_bake ${TEST_OUT}/runs/texture_bake)
set_tests_properties(texture_bake PROPERTIES TIMEOUT 120)

add_executable(test_shader_capabilities tests/test_shader_capabilities.cpp)
target_link_libraries(test_shader_capabilities PRIVATE vkplay_base)
add_test(NAME shader_capabilities COMMAND test_shader_capabilities ${CMAKE_BINARY_DIR}/shaders)

add_executable(test_skin tests/test_skin.cpp)
target_link_libraries(test_skin PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_skin shaders/skin.slang cs_skin)
add_test(NAME skin COMMAND test_skin ${TEST_OUT}/runs/skin)

# Commands of two frames in flight, looked at without a GPU.
add_executable(test_frames tests/test_frames.cpp)
target_link_libraries(test_frames PRIVATE vkplay_base)
add_test(NAME frames_in_flight COMMAND test_frames)
set_tests_properties(frames_in_flight PROPERTIES FIXTURES_SETUP accel_plan TIMEOUT 60)

add_executable(test_moving tests/test_moving.cpp)
target_link_libraries(test_moving PRIVATE vkplay_base)
add_test(NAME moving_things COMMAND test_moving ${TEST_OUT}/runs/moving_things)

add_executable(test_accel_plan tests/test_accel_plan.cpp)
target_link_libraries(test_accel_plan PRIVATE vkplay_base)
add_test(NAME accel_plan COMMAND test_accel_plan)

# CPU only. Reads sky.slang to compare it with the C++ copy, and the
# downloaded photographs if they are there.
add_executable(test_environment tests/test_environment.cpp)
target_link_libraries(test_environment PRIVATE vkplay_base)
target_compile_definitions(test_environment PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME environment COMMAND test_environment ${TEST_OUT}/runs/environment)
set_tests_properties(environment PROPERTIES TIMEOUT 240)

add_executable(test_night_sky tests/test_night_sky.cpp)
target_link_libraries(test_night_sky PRIVATE vkplay_base)
add_test(NAME night_sky COMMAND test_night_sky ${TEST_OUT}/runs/night_sky)
set_tests_properties(night_sky PROPERTIES TIMEOUT 120)

add_executable(test_fast_rays tests/test_fast_rays.cpp)
target_link_libraries(test_fast_rays PRIVATE vkplay_base)
add_test(NAME fast_rays COMMAND test_fast_rays)
set_tests_properties(fast_rays PROPERTIES FIXTURES_SETUP fast_rays)

add_executable(test_rain_map tests/test_rain_map.cpp)
target_link_libraries(test_rain_map PRIVATE vkplay_base)
add_test(NAME rain_map COMMAND test_rain_map ${CMAKE_SOURCE_DIR}/assets/models)

add_executable(test_light_list tests/test_light_list.cpp)
target_link_libraries(test_light_list PRIVATE vkplay_base)
add_test(NAME light_list COMMAND test_light_list ${CMAKE_SOURCE_DIR}/assets/models)
set_tests_properties(light_list PROPERTIES FIXTURES_SETUP light_list)

add_executable(test_path_plan tests/test_path_plan.cpp)
target_link_libraries(test_path_plan PRIVATE vkplay_base)
add_test(NAME path_plan COMMAND test_path_plan)

# The denoiser on a small world whose light is known. Its shaders run on the
# CPU, for which a debug build is too slow without optimisation.
add_subdirectory(tests/denoiser)
# The same for the fog, in a world of one box.
add_subdirectory(tests/fog)

# Shaders the foundation itself draws with.
vkplay_compile_shaders(base_shaders shaders/tonemap.slang shaders/pathtrace.slang shaders/pathfast.slang shaders/cachefill.slang shaders/sky_motion.slang
    shaders/taa.slang shaders/guides.slang shaders/realtime_paths.slang shaders/realtime_compose.slang
    shaders/denoise.slang shaders/bloom.slang shaders/auto_exposure.slang shaders/fog.slang shaders/steam.slang shaders/rain.slang shaders/rings_after.slang
    shaders/skin.slang)
add_dependencies(vkplay_base base_shaders)

# GPU tests: no window, but a GPU and the validation layers.
vkplay_compile_shaders(base_test_shaders tests/test_pbr_probe.slang tests/test_gbuffer_probe.slang
    tests/test_accel_probe.slang tests/test_environment_probe.slang)
foreach(test accel pbr pbr_sample tonemap gbuffer dlss dlss_rr upload failures)
    add_executable(test_${test} tests/test_${test}.cpp)
    target_link_libraries(test_${test} PRIVATE vkplay_base)
    add_dependencies(test_${test} base_test_shaders)
    add_test(NAME gpu_${test} COMMAND test_${test})
    set_tests_properties(gpu_${test} PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 60
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
# The material shaders once more without a GPU, translated to C++.
foreach(test pbr pbr_sample)
    vkplay_shader_on_cpu(test_${test} tests/test_pbr_probe.slang evaluate furnace sample_many sample_given add_up_cells
        numbers bent)
    add_test(NAME ${test}_on_cpu COMMAND test_${test} --cpu)
    set_tests_properties(${test}_on_cpu PROPERTIES TIMEOUT 120)
endforeach()

# ---- Between the scene and the eye --------------------------------------------
# On the CPU first; the GPU is then compared with it.
foreach(test bloom auto_exposure)
    add_executable(test_${test} tests/test_${test}.cpp)
    target_link_libraries(test_${test} PRIVATE vkplay_base)
    add_dependencies(test_${test} base_shaders)
    add_test(NAME ${test}_on_cpu COMMAND test_${test} --cpu)
    add_test(NAME gpu_${test} COMMAND test_${test})
    set_tests_properties(${test}_on_cpu PROPERTIES FIXTURES_SETUP ${test}_on_cpu TIMEOUT 240)
    set_tests_properties(gpu_${test} PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 120
        FIXTURES_REQUIRED ${test}_on_cpu WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
vkplay_shader_on_cpu(test_bloom shaders/bloom.slang cs_bloom_down cs_bloom_up)
vkplay_shader_on_cpu(test_auto_exposure shaders/auto_exposure.slang cs_measure cs_gather cs_adapt)
# What the camera makes of light from a .pfm file, to look at and to compare
# the renderer with.
add_executable(camera_on_cpu tests/camera_on_cpu.cpp)
target_link_libraries(camera_on_cpu PRIVATE vkplay_base)
vkplay_shader_on_cpu(camera_on_cpu shaders/bloom.slang cs_bloom_down cs_bloom_up)
vkplay_shader_on_cpu(camera_on_cpu shaders/auto_exposure.slang cs_measure cs_gather cs_adapt)

# What Ray Reconstruction is told about the surfaces, without a GPU.
add_executable(test_guides tests/test_guides.cpp)
target_link_libraries(test_guides PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_guides tests/test_guides_probe.slang guides_of_surfaces)
add_test(NAME guides_on_cpu COMMAND test_guides)

# Exit code 77: no DLSS here (other GPU, build without it), nothing tested.
# Never started when the CPU says the signs are wrong.
set_tests_properties(upscaler_conventions PROPERTIES FIXTURES_SETUP upscaler_conventions)
# Slow in debug builds: 160 s for the second one on a busy computer.
set_tests_properties(gpu_dlss gpu_dlss_rr PROPERTIES SKIP_RETURN_CODE 77 RUN_SERIAL ON TIMEOUT 600
    FIXTURES_REQUIRED upscaler_conventions)

# ---- The radiance cache's table --------------------------------------------------
# On the CPU with eight threads. The GPU never gets it when that has failed.
vkplay_compile_shaders(cache_test_shaders tests/test_cache_probe.slang)
add_executable(test_radiance_cache tests/test_radiance_cache.cpp)
target_link_libraries(test_radiance_cache PRIVATE vkplay_base)
add_dependencies(test_radiance_cache cache_test_shaders)
vkplay_shader_on_cpu(test_radiance_cache tests/test_cache_probe.slang cache_add_samples cache_resolve_all cache_read_samples)
add_test(NAME radiance_cache_on_cpu COMMAND test_radiance_cache --cpu)
add_test(NAME gpu_radiance_cache COMMAND test_radiance_cache)
set_tests_properties(radiance_cache_on_cpu PROPERTIES TIMEOUT 120 FIXTURES_SETUP radiance_cache)
set_tests_properties(gpu_radiance_cache PROPERTIES LABELS cache_1_table ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 120
    FIXTURES_REQUIRED radiance_cache WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# ---- Motion vectors and temporal anti-aliasing ---------------------------------
# Each runs on the GPU and, its shader translated to C++, on the CPU.
vkplay_compile_shaders(motion_test_shaders tests/test_motion_probe.slang tests/test_motion_draw.slang)
add_executable(test_motion tests/test_motion.cpp)
target_link_libraries(test_motion PRIVATE vkplay_base)
add_dependencies(test_motion motion_test_shaders)
vkplay_shader_on_cpu(test_motion tests/test_motion_probe.slang motion_of_points)
add_test(NAME motion_on_cpu COMMAND test_motion --cpu)
add_test(NAME gpu_motion COMMAND test_motion)
add_executable(test_taa tests/test_taa.cpp)
target_link_libraries(test_taa PRIVATE vkplay_base)
add_dependencies(test_taa base_shaders)
vkplay_shader_on_cpu(test_taa tests/test_taa_probe.slang compare_arrays resolve_arrays)
add_test(NAME taa_on_cpu COMMAND test_taa --cpu)
add_test(NAME gpu_taa COMMAND test_taa)
set_tests_properties(taa_on_cpu PROPERTIES TIMEOUT 600)
set_tests_properties(gpu_motion gpu_taa PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 600
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# Much work on the CPU, unoptimised in debug. Never started when the plan
# is wrong: a GPU sent to the wrong memory can take the desktop down.
set_tests_properties(accel_plan PROPERTIES FIXTURES_SETUP accel_plan)
set_tests_properties(texture_bake PROPERTIES FIXTURES_SETUP upload_plan)
set_tests_properties(gpu_upload PROPERTIES FIXTURES_REQUIRED upload_plan)
set_tests_properties(vertex_pack PROPERTIES FIXTURES_SETUP accel_plan)   # a GPU test must not run on data that is wrong
set_tests_properties(gpu_accel PROPERTIES TIMEOUT 240 FIXTURES_REQUIRED accel_plan)
# The top level built anew for one moment after another. Only once the checks
# in moving_things have passed as well.
add_test(NAME gpu_accel_moving COMMAND test_accel moving)
set_tests_properties(moving_things PROPERTIES FIXTURES_SETUP accel_plan)
set_tests_properties(gpu_accel_moving PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 240
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR} FIXTURES_REQUIRED accel_plan)

# Skins: first the compute pass alone, read back; then vertices, structures and
# rays together. Neither before their CPU tests have passed.
add_dependencies(test_skin base_shaders)
add_test(NAME gpu_skin COMMAND test_skin gpu)
add_test(NAME gpu_accel_skins COMMAND test_accel skins)
set_tests_properties(skin PROPERTIES FIXTURES_SETUP accel_plan)
set_tests_properties(gpu_skin gpu_accel_skins PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 240
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR} FIXTURES_REQUIRED accel_plan)

# Only when the C++ copy of the same lookups is right.
add_executable(test_environment_gpu tests/test_environment_gpu.cpp)
target_link_libraries(test_environment_gpu PRIVATE vkplay_base)
add_dependencies(test_environment_gpu base_test_shaders)
add_test(NAME gpu_environment COMMAND test_environment_gpu)
set_tests_properties(environment PROPERTIES FIXTURES_SETUP environment)
set_tests_properties(gpu_environment PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 60
    FIXTURES_REQUIRED environment WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
add_subdirectory(reference)
