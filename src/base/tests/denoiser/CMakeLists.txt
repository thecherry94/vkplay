include(${CMAKE_SOURCE_DIR}/cmake/OptimisedDebug.cmake)

add_executable(test_denoiser ../test_denoiser.cpp)
target_link_libraries(test_denoiser PRIVATE vkplay_base)
vkplay_shader_on_cpu(test_denoiser ../../shaders/denoise.slang cs_accumulate cs_repair cs_filter cs_sun)
add_test(NAME denoiser_on_cpu COMMAND test_denoiser)
set_tests_properties(denoiser_on_cpu PROPERTIES TIMEOUT 300)   # took 145 s beside four builds
