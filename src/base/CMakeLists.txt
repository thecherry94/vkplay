# The foundation. Knows nothing about any particular scene.
add_library(vkplay_base STATIC
    accel.cpp
    accel_plan.cpp
    app.cpp
    assets.cpp
    benchmark.cpp
    buffer.cpp
    camera.cpp
    camera_path.cpp
    compute.cpp
    display_image.cpp
    frustum.cpp
    gbuffer.cpp
    gpu.cpp
    gpu_timers.cpp
    headless.cpp
    image.cpp
    image_io.cpp
    log.cpp
    mesh_data.cpp
    mesh_gpu.cpp
    model.cpp
    model_data.cpp
    motion.cpp
    options.cpp
    pipeline.cpp
    platform.cpp
    presenter.cpp
    selftest.cpp
    shader.cpp
    swapchain.cpp
    taa.cpp
    texture_table.cpp
    tonemap.cpp
    ui.cpp
    vk_util.cpp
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
    VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
target_link_libraries(vkplay_base
    PUBLIC vkplay_warnings volk glfw glm::glm GPUOpen::VulkanMemoryAllocator imgui
    PRIVATE stb cgltf)

add_executable(test_options tests/test_options.cpp)
target_link_libraries(test_options PRIVATE vkplay_base)
add_test(NAME options COMMAND test_options)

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

add_executable(test_frustum tests/test_frustum.cpp)
target_link_libraries(test_frustum PRIVATE vkplay_base)
add_test(NAME view_culling COMMAND test_frustum)

add_executable(test_model_data tests/test_model_data.cpp)
target_link_libraries(test_model_data PRIVATE vkplay_base)
add_test(NAME model_loader COMMAND test_model_data ${TEST_OUT}/runs/model_loader)

add_executable(test_accel_plan tests/test_accel_plan.cpp)
target_link_libraries(test_accel_plan PRIVATE vkplay_base)
add_test(NAME accel_plan COMMAND test_accel_plan)

# Shaders the foundation itself draws with.
vkplay_compile_shaders(base_shaders shaders/tonemap.slang shaders/sky_motion.slang shaders/taa.slang)
add_dependencies(vkplay_base base_shaders)

# GPU tests: no window, but a GPU and the validation layers.
vkplay_compile_shaders(base_test_shaders tests/test_pbr_probe.slang tests/test_gbuffer_probe.slang
    tests/test_accel_probe.slang)
foreach(test accel pbr tonemap gbuffer)
    add_executable(test_${test} tests/test_${test}.cpp)
    target_link_libraries(test_${test} PRIVATE vkplay_base)
    add_dependencies(test_${test} base_test_shaders)
    add_test(NAME gpu_${test} COMMAND test_${test})
    set_tests_properties(gpu_${test} PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 60
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()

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
vkplay_shader_on_cpu(test_taa tests/test_taa_probe.slang resolve_arrays)
add_test(NAME taa_on_cpu COMMAND test_taa --cpu)
add_test(NAME gpu_taa COMMAND test_taa)
set_tests_properties(taa_on_cpu PROPERTIES TIMEOUT 600)
set_tests_properties(gpu_motion gpu_taa PROPERTIES ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1 TIMEOUT 600
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# Much work on the CPU, unoptimised in debug. Never started when the plan
# is wrong: a GPU sent to the wrong memory can take the desktop down.
set_tests_properties(accel_plan PROPERTIES FIXTURES_SETUP accel_plan)
set_tests_properties(gpu_accel PROPERTIES TIMEOUT 240 FIXTURES_REQUIRED accel_plan)
