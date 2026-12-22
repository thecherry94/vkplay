# Compiles Slang shaders to SPIR-V with the Vulkan SDK's slangc.
#
#   vkplay_compile_shaders(<target name> a.slang b.slang ...)
#   add_dependencies(<whatever needs them> <target name>)
#
# Paths are relative to the calling CMakeLists.txt. Each <name>.slang becomes
# ${CMAKE_BINARY_DIR}/shaders/<name>.spv, which is next to the executable, so
# shader file names must be unique across the project. One .spv holds all
# entry points of its file, under their own names (vs_main, fs_main, ...).
# Modules shared between shaders live in src/base/shaders (import <name>;).
# Matrices are laid out column by column, as GLM stores them, so a glm::mat4
# can be copied into a shader variable as it is and used as mul(M, v).
find_program(SLANGC slangc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)

function(vkplay_compile_shaders target)
    set(out_dir ${CMAKE_BINARY_DIR}/shaders)
    set(outputs "")
    foreach(src ${ARGN})
        get_filename_component(name ${src} NAME_WE)
        set(in ${CMAKE_CURRENT_SOURCE_DIR}/${src})
        set(out ${out_dir}/${name}.spv)
        add_custom_command(
            OUTPUT ${out}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${out_dir}
            COMMAND ${SLANGC} ${in} -target spirv -profile spirv_1_6 -fvk-use-entrypoint-name
                    -matrix-layout-column-major
                    -I ${CMAKE_SOURCE_DIR}/src/base/shaders -depfile ${out}.d -o ${out}
            DEPENDS ${in}
            DEPFILE ${out}.d   # rebuild when an imported module changes
            COMMENT "slangc ${src}"
            VERBATIM)
        list(APPEND outputs ${out})
    endforeach()
    add_custom_target(${target} DEPENDS ${outputs})
endfunction()

# One more .spv from a file, named <name>.spv and compiled with extra options:
#
#   vkplay_compile_shader_as(<existing target> <name> <file.slang> <option> ...)
function(vkplay_compile_shader_as target name src)
    set(in ${CMAKE_CURRENT_SOURCE_DIR}/${src})
    set(out ${CMAKE_BINARY_DIR}/shaders/${name}.spv)
    add_custom_command(
        OUTPUT ${out}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/shaders
        COMMAND ${SLANGC} ${in} -target spirv -profile spirv_1_6 -fvk-use-entrypoint-name -matrix-layout-column-major ${ARGN}
                -I ${CMAKE_SOURCE_DIR}/src/base/shaders -depfile ${out}.d -o ${out}
        DEPENDS ${in}
        DEPFILE ${out}.d
        COMMENT "slangc ${src} as ${name}"
        VERBATIM)
    add_custom_target(${target}_${name} DEPENDS ${out})
    add_dependencies(${target} ${target}_${name})
endfunction()

# Translates compute entry points to C++ and adds them to an executable, so
# that a test can run the very same shader without a GPU:
#
#   vkplay_shader_on_cpu(<executable> <file.slang> <entry> <entry> ...)
#
# Each becomes `void <entry>(range, nullptr, globals)`; see tests/probe.h.
# Only for shaders that need nothing but buffers read through addresses.
function(vkplay_shader_on_cpu target src)
    get_filename_component(name ${src} NAME_WE)
    get_filename_component(in ${src} ABSOLUTE)
    set(out ${CMAKE_CURRENT_BINARY_DIR}/${name}_on_cpu.cpp)
    set(entries "")
    foreach(entry ${ARGN})
        list(APPEND entries -entry ${entry} -stage compute)
    endforeach()
    add_custom_command(
        OUTPUT ${out}
        COMMAND ${SLANGC} ${in} -target cpp -matrix-layout-column-major ${entries}
                -I ${CMAKE_SOURCE_DIR}/src/base/shaders -depfile ${out}.d -o ${out}
        DEPENDS ${in}
        DEPFILE ${out}.d
        COMMENT "slangc ${src} (to C++)"
        VERBATIM)
    target_sources(${target} PRIVATE ${out})
    # Generated code: not ours to keep free of warnings.
    set_source_files_properties(${out} PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/W0,-w>")
endfunction()
