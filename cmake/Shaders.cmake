# Compiles Slang shaders to SPIR-V with the Vulkan SDK's slangc.
#
#   vkplay_compile_shaders(<target> shaders/a.slang shaders/b.slang ...)
#
# Each <name>.slang becomes ${CMAKE_BINARY_DIR}/shaders/<name>.spv, which is
# next to the executable. One .spv holds all entry points of its file, under
# their own names (vs_main, fs_main, ...).
find_program(SLANGC slangc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)

function(vkplay_compile_shaders target)
    set(out_dir ${CMAKE_BINARY_DIR}/shaders)
    set(outputs "")
    foreach(src ${ARGN})
        get_filename_component(name ${src} NAME_WE)
        set(in ${CMAKE_SOURCE_DIR}/${src})
        set(out ${out_dir}/${name}.spv)
        add_custom_command(
            OUTPUT ${out}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${out_dir}
            COMMAND ${SLANGC} ${in} -target spirv -profile spirv_1_6 -fvk-use-entrypoint-name -o ${out}
            DEPENDS ${in}
            COMMENT "slangc ${src}"
            VERBATIM)
        list(APPEND outputs ${out})
    endforeach()
    add_custom_target(${target}_shaders DEPENDS ${outputs})
    add_dependencies(${target} ${target}_shaders)
endfunction()
