# The foundation. Knows nothing about any particular scene.
add_library(vkplay_base STATIC
    app.cpp
    assets.cpp
    benchmark.cpp
    buffer.cpp
    camera.cpp
    display_image.cpp
    gpu.cpp
    gpu_timers.cpp
    headless.cpp
    image.cpp
    image_io.cpp
    log.cpp
    mesh_data.cpp
    mesh_gpu.cpp
    options.cpp
    pipeline.cpp
    platform.cpp
    presenter.cpp
    selftest.cpp
    shader.cpp
    swapchain.cpp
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
    PRIVATE stb)

add_executable(test_options tests/test_options.cpp)
target_link_libraries(test_options PRIVATE vkplay_base)
add_test(NAME options COMMAND test_options)

add_executable(test_camera tests/test_camera.cpp)
target_link_libraries(test_camera PRIVATE vkplay_base)
add_test(NAME camera COMMAND test_camera)

add_executable(test_benchmark tests/test_benchmark.cpp)
target_link_libraries(test_benchmark PRIVATE vkplay_base)
add_test(NAME benchmark_statistics COMMAND test_benchmark)

add_executable(test_mesh tests/test_mesh.cpp)
target_link_libraries(test_mesh PRIVATE vkplay_base)
add_test(NAME mesh COMMAND test_mesh)
