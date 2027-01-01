cmake_minimum_required(VERSION 3.25)
project(vkplay LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# All executables next to each other; compiled shaders go to shaders/ there.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Vulkan headers and slangc come from the installed SDK on Windows and are
# downloaded on Linux, at the same versions. We never link the Vulkan library:
# volk loads the functions at run time.
if(WIN32)
    find_package(Vulkan REQUIRED)
else()
    include(cmake/LinuxInputs.cmake)
endif()

# ---- Third-party code, pinned -------------------------------------------
include(FetchContent)

set(VOLK_PULL_IN_VULKAN OFF CACHE BOOL "" FORCE)
if(WIN32)
    set(VOLK_STATIC_DEFINES VK_USE_PLATFORM_WIN32_KHR CACHE STRING "" FORCE)
endif()
FetchContent_Declare(volk
    GIT_REPOSITORY https://github.com/zeux/volk.git
    GIT_TAG vulkan-sdk-1.4.370.0   # keep in step with the installed Vulkan SDK
    GIT_SHALLOW ON SYSTEM)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW ON SYSTEM)

FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
    GIT_SHALLOW ON SYSTEM)

FetchContent_Declare(VulkanMemoryAllocator
    GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
    GIT_TAG v3.5.0
    GIT_SHALLOW ON SYSTEM)

# stb has no CMake project; SOURCE_SUBDIR points nowhere so only the
# download happens.
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
    SOURCE_SUBDIR does-not-exist)

# Dear ImGui has no CMake project either; the library target is defined below.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.1
    GIT_SHALLOW ON
    SOURCE_SUBDIR does-not-exist)

# cgltf: a glTF 2.0 parser in one C header.
FetchContent_Declare(cgltf
    GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
    GIT_TAG v1.15
    GIT_SHALLOW ON
    SOURCE_SUBDIR does-not-exist)

# MikkTSpace: the tangents normal maps are baked for. One C file.
FetchContent_Declare(mikktspace
    GIT_REPOSITORY https://github.com/mmikk/MikkTSpace.git
    GIT_TAG 3e895b49d05ea07e4c2133156cfa94369e19e409
    SOURCE_SUBDIR does-not-exist)

# bc7enc_rdo: encoders for block-compressed textures (BC7, BC5, BC4) in plain
# C++. MIT or public domain. Its own CMake project builds a command-line tool;
# the library target is in cmake/bc7enc.
FetchContent_Declare(bc7enc
    GIT_REPOSITORY https://github.com/richgel999/bc7enc_rdo.git
    GIT_TAG b9438627eef73a1157e84201b6fa6eb2ffd6d9f0
    SOURCE_SUBDIR does-not-exist)

# ufbx: a reader for FBX files in one C file, MIT or public domain. Only for the
# tools: people made by others come in that format (scripts/fetch-person.cmake).
FetchContent_Declare(ufbx
    GIT_REPOSITORY https://github.com/ufbx/ufbx.git
    GIT_TAG v0.25.0
    GIT_SHALLOW ON
    SOURCE_SUBDIR does-not-exist)

# miniaudio: opens the loudspeakers, on every system, in one C file. Public domain or MIT-0. This is 0.11.26.
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 877ea4a7c2601c7b0f2a44e83dfac42e6470fea6
    SOURCE_SUBDIR does-not-exist)

FetchContent_MakeAvailable(volk glfw glm VulkanMemoryAllocator stb imgui cgltf mikktspace bc7enc ufbx miniaudio)

target_link_libraries(volk PUBLIC Vulkan::Headers)

add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})

add_library(cgltf INTERFACE)
target_include_directories(cgltf SYSTEM INTERFACE ${cgltf_SOURCE_DIR})

# Without its asserts, also in debug: they would let a damaged model end the
# program.
add_library(mikktspace STATIC ${mikktspace_SOURCE_DIR}/mikktspace.c)
target_include_directories(mikktspace SYSTEM PUBLIC ${mikktspace_SOURCE_DIR})
target_compile_definitions(mikktspace PRIVATE NDEBUG)

add_subdirectory(cmake/bc7enc)

add_library(ufbx STATIC ${ufbx_SOURCE_DIR}/ufbx.c)
target_include_directories(ufbx SYSTEM PUBLIC ${ufbx_SOURCE_DIR})

# Only what opens a device; mixing is done in base/sound.cpp. It looks for the system's own sound libraries when it runs, and needs none to be built.
add_library(miniaudio STATIC ${miniaudio_SOURCE_DIR}/miniaudio.c)
target_include_directories(miniaudio SYSTEM PUBLIC ${miniaudio_SOURCE_DIR})
target_compile_definitions(miniaudio PUBLIC MA_NO_DECODING MA_NO_ENCODING MA_NO_GENERATION MA_NO_RESOURCE_MANAGER MA_NO_NODE_GRAPH MA_NO_ENGINE)
find_package(Threads REQUIRED)
target_link_libraries(miniaudio PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

# Dear ImGui with its GLFW and Vulkan backends. The Vulkan backend takes its
# functions from volk, like the rest of the program.
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_VULKAN_USE_VOLK VK_NO_PROTOTYPES)
target_link_libraries(imgui PUBLIC volk glfw)
if(NOT WIN32)
    target_compile_definitions(imgui PRIVATE GLFW_INCLUDE_NONE)   # or GLFW asks for OpenGL's header
endif()

# ---- Shared build helpers --------------------------------------------------
add_library(vkplay_warnings INTERFACE)
if(MSVC)
    target_compile_options(vkplay_warnings INTERFACE /W4 /permissive- /utf-8)
    target_compile_definitions(vkplay_warnings INTERFACE
        _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    # Not -Wextra: it objects to `condition ? SOME_BIT : 0` and to structs of
    # which only some members are named, both everywhere in Vulkan code. Unused
    # functions: tests share helpers in headers, and none uses all of them.
    target_compile_options(vkplay_warnings INTERFACE -Wall -Wunused-parameter -Wno-unused-function)
    # An index past the end stops a debug build, as with MSVC's library.
    target_compile_definitions(vkplay_warnings INTERFACE $<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>)
endif()

# Compressed textures are kept here, so that only the first start with a model
# compresses them. Outside the preset's folder: debug and release share them.
# Can be deleted at any time.
set(VKPLAY_TEXTURE_CACHE "${CMAKE_SOURCE_DIR}/build/texture-cache" CACHE PATH "Where compressed textures are kept")

include(cmake/Shaders.cmake)
include(cmake/Dlss.cmake)
include(cmake/Fonts.cmake)

enable_testing()
set(TEST_OUT ${CMAKE_BINARY_DIR}/test-out)

# book-begin: run-test
# vkplay_run_test(<name> CODE <exit code> [REGEX <re>] [WITHOUT <re>] ARGS <vkplay args...>)
# Runs vkplay and checks its exit code and (optionally) its output: what must
# appear, and what must not although the program goes on after it.
function(vkplay_run_test name)
    cmake_parse_arguments(T "" "CODE;REGEX;WITHOUT" "ARGS" ${ARGN})
    set(cmd "$<TARGET_FILE:vkplay>" ${T_ARGS})
    string(REPLACE ";" "\\;" cmd "${cmd}")
    set(defs "-DCMD=${cmd}" "-DEXPECT_CODE=${T_CODE}")
    if(DEFINED T_REGEX)
        list(APPEND defs "-DEXPECT_REGEX=${T_REGEX}")
    endif()
    if(DEFINED T_WITHOUT)
        list(APPEND defs "-DREFUSE_REGEX=${T_WITHOUT}")
    endif()
    # Each run writes vkplay.log into its working directory. One directory
    # per test, so tests can run at the same time.
    list(APPEND defs "-DWORKDIR=${TEST_OUT}/runs/${name}")
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND} ${defs} -P ${CMAKE_SOURCE_DIR}/tests/run_expect.cmake)
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()
# book-end: run-test

# ---- Our code --------------------------------------------------------------
# src/base    the foundation: window, device, presentation, helpers
# src/game    the rules of the space game: no Vulkan, no window
# src/scenes  the project side: one folder per scene
add_subdirectory(src/base)
add_subdirectory(src/game)

add_executable(vkplay src/main.cpp)
target_link_libraries(vkplay PRIVATE vkplay_base vkplay_scenes)

add_subdirectory(src/scenes)
add_subdirectory(tools)

# ---- Tests of the program as a whole --------------------------------------
# (Tests of one scene live in that scene's folder.)
vkplay_run_test(bad_usage CODE 2 REGEX "Usage" ARGS --bogus)
vkplay_run_test(list_gpus CODE 0 REGEX "selected: " ARGS --list-gpus)
vkplay_run_test(gpu_not_found CODE 1 REGEX "no-such-gpu" ARGS --gpu no-such-gpu --list-gpus)

# An unknown scene is a usage error that names the scenes that do exist.
vkplay_run_test(unknown_scene CODE 2 REGEX "no-such-scene.*triangle" ARGS --scene no-such-scene)
vkplay_run_test(help_lists_scenes CODE 0 REGEX "Scenes:.*triangle.*time_of_day" ARGS --help)

vkplay_run_test(screenshot_bad_path CODE 1 REGEX "no-such-dir"
    ARGS --screenshot ${TEST_OUT}/no-such-dir/x.png)

# An --assets folder that does not exist stops every scene at start-up,
# also one that would never load anything from it.
vkplay_run_test(assets_bad_dir CODE 1 REGEX "no-such-assets"
    ARGS --scene triangle --assets no-such-assets --screenshot ${TEST_OUT}/assets_bad_dir.png)

# The judge of these runs, run_expect.cmake: words that must not appear make a
# test fail although everything else is as expected. No program of ours runs.
foreach(case "accepts:set up" "refuses:set up, then gave up")
    string(REPLACE ":" ";" case ${case})
    list(GET case 0 verdict)
    list(GET case 1 said)
    add_test(NAME run_expect_${verdict} COMMAND ${CMAKE_COMMAND} "-DCMD=${CMAKE_COMMAND};-E;echo;${said}"
        -DEXPECT_CODE=0 "-DEXPECT_REGEX=set up" "-DREFUSE_REGEX=gave up|doing without"
        -P ${CMAKE_SOURCE_DIR}/tests/run_expect.cmake)
endforeach()
set_tests_properties(run_expect_refuses PROPERTIES PASS_REGULAR_EXPRESSION "must not appear")

# Screenshots need no window, no desktop and do not wait for the display:
# 1200 frames would take 20 s at 60 Hz.
vkplay_run_test(screenshot_needs_no_window CODE 0 REGEX "without a window"
    ARGS --scene triangle --size 320x180 --screenshot ${TEST_OUT}/no_window.png)
vkplay_run_test(screenshot_is_not_vsynced CODE 0
    ARGS --scene triangle --size 640x360 --frames 1200 --screenshot ${TEST_OUT}/no_vsync.png)
set_tests_properties(screenshot_is_not_vsynced PROPERTIES TIMEOUT 10 RUN_SERIAL ON)

# Every GPU of this machine can start it, and draw the rain in real time.
add_test(NAME gpu_every COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:vkplay> -DOUT=${TEST_OUT}/every_gpu
    "-DARGS=--model ${CMAKE_SOURCE_DIR}/assets/models/reference/puddles.gltf --camera 0,0.4,0.5,0,-14 --size 96x64 --frames 3 --validate --set renderer=2 --set rain=1 --set upscaler=1"
    -P ${CMAKE_SOURCE_DIR}/tests/every_gpu.cmake)
set_tests_properties(gpu_every PROPERTIES RUN_SERIAL ON TIMEOUT 300 ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1)

# A program that does not want DLSS leaves NVIDIA's library alone (base/ngx.cpp).
if(WIN32 AND VKPLAY_DLSS)
    add_test(NAME gpu_wakes_no_updater COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File ${CMAKE_SOURCE_DIR}/tests/no_updater.ps1
        $<TARGET_FILE:vkplay> ${TEST_OUT}/no_updater)
    set_tests_properties(gpu_wakes_no_updater PROPERTIES RUN_SERIAL ON TIMEOUT 120 ENVIRONMENT DISABLE_VULKAN_OBS_CAPTURE=1)
endif()

# --record: the numbered pictures are those that shorter runs would end with.
set(record_scene --scene shapes --size 320x180 --path orbit:2 --screenshot)
vkplay_run_test(record CODE 0 ARGS ${record_scene} ${TEST_OUT}/record.png --frames 4 --record 2)
foreach(frame 2 3)
    math(EXPR frames "${frame} + 1")
    vkplay_run_test(record_until_${frame} CODE 0 ARGS ${record_scene} ${TEST_OUT}/record_until_${frame}.png --frames ${frames})
    add_test(NAME record_${frame}_content COMMAND ${CMAKE_COMMAND} -E compare_files
        ${TEST_OUT}/record_000${frame}.png ${TEST_OUT}/record_until_${frame}.png)
    set_tests_properties(record_${frame}_content PROPERTIES FIXTURES_REQUIRED record)
    set_tests_properties(record_until_${frame} PROPERTIES FIXTURES_SETUP record)
endforeach()
set_tests_properties(record PROPERTIES FIXTURES_SETUP record)

# --flight: after its end the camera stands where its last line says.
file(WRITE ${CMAKE_BINARY_DIR}/flight.txt "# seconds x y z yaw pitch\n0  0 1.5 4 0 -12\n0.1  1 2 4 20 -20\n")
file(WRITE ${CMAKE_BINARY_DIR}/not_a_flight.txt "0 0 1.5 4 0 -12\n0.1 1 2 4\n")
vkplay_run_test(flight CODE 0 ARGS --scene shapes --size 320x180 --frames 8 --flight ${CMAKE_BINARY_DIR}/flight.txt --screenshot ${TEST_OUT}/flight.png)
vkplay_run_test(flight_end CODE 0 ARGS --scene shapes --size 320x180 --frames 8 --camera 1,2,4,20,-20 --screenshot ${TEST_OUT}/flight_end.png)
add_test(NAME flight_content COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/flight.png ${TEST_OUT}/flight_end.png)
set_tests_properties(flight flight_end PROPERTIES FIXTURES_SETUP flight)
set_tests_properties(flight_content PROPERTIES FIXTURES_REQUIRED flight)
vkplay_run_test(flight_bad_file CODE 1 REGEX "line 2 is not" ARGS --scene shapes --size 320x180 --flight ${CMAKE_BINARY_DIR}/not_a_flight.txt --screenshot ${TEST_OUT}/x.png)

# --benchmark: exits by itself and writes plausible numbers, also when only
# one frame is measured (fewer than there are frames in flight).
foreach(frames 20 1)
    vkplay_run_test(benchmark_${frames} CODE 0 REGEX "frame +median" ARGS --scene shapes --size 640x360 --frames ${frames}
        --validate --benchmark ${TEST_OUT}/benchmark_${frames}.json)
    add_test(NAME benchmark_${frames}_json COMMAND ${CMAKE_COMMAND} -DJSON=${TEST_OUT}/benchmark_${frames}.json
        -DFRAMES=${frames} -P ${CMAKE_SOURCE_DIR}/tests/benchmark_check.cmake)
    set_tests_properties(benchmark_${frames} PROPERTIES FIXTURES_SETUP benchmark_${frames})
    set_tests_properties(benchmark_${frames}_json PROPERTIES FIXTURES_REQUIRED benchmark_${frames})
endforeach()

# The comparison script: equal results pass, a slower pass and another model
# do not.
add_test(NAME benchmark_compare COMMAND ${CMAKE_COMMAND} -DDIR=${TEST_OUT}/runs/benchmark_compare
    -P ${CMAKE_SOURCE_DIR}/tests/benchmark_compare_test.cmake)

# scripts/show.ps1 (Windows) and scripts/show.sh (Linux) open the same thing.
add_test(NAME show_scripts_agree COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_SOURCE_DIR}/scripts
    -P ${CMAKE_SOURCE_DIR}/tests/show_scripts_agree.cmake)
# They start a scene without the person of the lane if he was made before the lane last changed.
if(WIN32)
    set(show_shell powershell -NoProfile -ExecutionPolicy Bypass -File)
else()
    set(show_shell bash)
endif()
add_test(NAME show_scripts_old_person COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_SOURCE_DIR}/scripts -DWORK=${TEST_OUT}/runs/show_scripts_old_person
    "-DSHELL=${show_shell}" -P ${CMAKE_SOURCE_DIR}/tests/show_old_person.cmake)

# scripts/dev.sh on computers that nobody here has.
if(UNIX)
    add_test(NAME dev_sh_finds_the_gpu COMMAND bash ${CMAKE_SOURCE_DIR}/tests/dev_sh_test.sh ${TEST_OUT})
endif()

# Visible window that resizes, minimises, restores and closes itself.
vkplay_run_test(selftest CODE 0 ARGS --scene shapes --validate --selftest)
set_tests_properties(selftest PROPERTIES RUN_SERIAL ON)   # a visible window, one at a time

# book-begin: self-check-tests
# The self-check itself: a validation error must end in exit code 3, and
# synchronisation validation must be switched on. --inject-error commits a
# deliberate offence of each kind.
vkplay_run_test(validation_error_exit_code CODE 3 REGEX "validation error"
    ARGS --validate --inject-error validation --list-gpus)
vkplay_run_test(sync_validation_enabled CODE 3 REGEX "WRITE_AFTER_WRITE"
    ARGS --validate --inject-error sync --list-gpus)
# The layer would keep quiet about the eleventh message of a kind.
vkplay_run_test(validation_counts_them_all CODE 3 REGEX "20 validation error"
    ARGS --validate --inject-error many --list-gpus)
# book-end: self-check-tests

# The book (docs/book) quotes the code by reference. This fails when a
# chapter points at a region, file or figure that no longer exists.
add_test(NAME book_references
    COMMAND ${CMAKE_COMMAND} -DBOOK_DIR=${CMAKE_SOURCE_DIR}/docs/book -DREPO_DIR=${CMAKE_SOURCE_DIR}
            -P ${CMAKE_SOURCE_DIR}/tests/book_check.cmake)
# The check itself, on a book that is broken on purpose.
add_test(NAME book_check_rejects_broken_references
    COMMAND ${CMAKE_COMMAND} -DTESTS_DIR=${CMAKE_SOURCE_DIR}/tests
            -P ${CMAKE_SOURCE_DIR}/tests/book_check_selftest.cmake)

# The book as pages (tools/book, scripts/book.ps1). Python is needed for
# nothing else, so without it only these three tests are missing.
find_package(Python3 3.9 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME book_converter
        COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/book/test_book.py)
    add_test(NAME book_builds
        COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/book/build_book.py --out ${TEST_OUT}/book)
    # What starts all these tests, one program on the graphics card at a time.
    add_test(NAME test_runner
        COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/run/test_run.py)
    add_test(NAME switch_computers
        COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/run/test_switch.py)
    # Squares of 8 m and what the land is painted with give back as much light as a fine field, within three tenths in each colour. On bare earth they do not, and that must be noticed.
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        foreach(on "" "--earth")
            string(REPLACE "--" "_catches_" suffix "${on}")
            add_test(NAME land_gives_back_its_light${suffix} COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/measure/canopy.py --build ${CMAKE_RUNTIME_OUTPUT_DIRECTORY} --land ${CMAKE_BINARY_DIR}/land --kind tall --sizes 0 2 --samples 12 --check 0.3 ${on})
            set_tests_properties(land_gives_back_its_light${suffix} PROPERTIES FIXTURES_REQUIRED land WORKING_DIRECTORY ${TEST_OUT}/runs/land PROCESSORS 6 TIMEOUT 300)
        endforeach()
        set_tests_properties(land_gives_back_its_light_catches_earth PROPERTIES WILL_FAIL TRUE)
    endif()
    # Our ships as Blender wrote them (tools/space): counts, size, tangents, textures, engines and muzzles where the game knows them; and every damage it can think of is noticed.
    foreach(ship fighter skua marabou)
        add_test(NAME space_${ship}_file COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/check_ship.py ${CMAKE_SOURCE_DIR}/assets/models/space/${ship}/${ship}.gltf --catch)
    endforeach()
    # The shapes that shots, shields and rocks meet, measured from the same files.
    # In parts that run side by side; all of them together are every shape there is (the last one leaves out those of the others).
    set(space_shapes_craft shuttle courier hauler freighter tanker digger liner cutter ferry yacht wren dipper plover siskin rook heron swift linnet harbour quay tarn)
    set(space_shapes_capitals frigate caracara goshawk mounted)
    set(space_shapes_nest nest)
    set(space_shapes_fighters fighter heavy light lancer gnat bulwark harrier shrike gyrfalcon buzzard)
    set(space_shapes_rest meridian stranger great_mouth shielder turret reactor dish mine shipyard)
    foreach(part craft capitals nest fighters rest)
        list(TRANSFORM space_shapes_${part} PREPEND only= OUTPUT_VARIABLE only)
        add_test(NAME space_hulls_are_what_is_written_${part} COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/hulls.py ${CMAKE_SOURCE_DIR}/assets --check ${only})
        set_tests_properties(space_hulls_are_what_is_written_${part} PROPERTIES PROCESSORS 2 TIMEOUT 300)
    endforeach()
    # Nobody forgets a new one.
    file(GLOB space_shapes RELATIVE ${CMAKE_SOURCE_DIR}/assets/game CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/game/hulls/*.hull ${CMAKE_SOURCE_DIR}/assets/game/places/*.hull)
    foreach(shape ${space_shapes})
        get_filename_component(name ${shape} NAME_WE)
        if(NOT name IN_LIST space_shapes_craft AND NOT name IN_LIST space_shapes_capitals AND NOT name IN_LIST space_shapes_nest AND NOT name IN_LIST space_shapes_fighters AND NOT name IN_LIST space_shapes_rest)
            message(FATAL_ERROR "assets/game/${shape} is checked by no test: put it into one of the lists space_shapes_*")
        endif()
    endforeach()
    # What large things in space look like is written by programs as well. Each of them refuses craft of which something hangs in space or is open (tools/space/whole.py), and that is tried on boxes.
    add_test(NAME space_whole_notices COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/whole.py)
    add_test(NAME space_station_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/station.py ${CMAKE_SOURCE_DIR}/assets/models/space/station --check)
    add_test(NAME space_mine_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/mine.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    add_test(NAME space_shipyard_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/shipyard.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    add_test(NAME space_outposts_are_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/outposts.py ${CMAKE_SOURCE_DIR}/assets/models/space --check only=outposts)
    add_test(NAME space_craft_are_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/outposts.py ${CMAKE_SOURCE_DIR}/assets/models/space --check only=craft)
    add_test(NAME space_nest_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/nest.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    add_test(NAME space_gate_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/gate.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    add_test(NAME space_workshop_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/workshop.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    add_test(NAME space_arms_are_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/arms.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    add_test(NAME space_kin_are_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/kin.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    # Their wreckage is torn out of these very ships: whoever changes one runs tools/space/wrecks.py as well.
    add_test(NAME space_wrecks_are_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/space/wrecks.py ${CMAKE_SOURCE_DIR}/assets/models/space --check)
    # Who is in the town's streets: written by a program, and never by hand.
    add_test(NAME people_town_is_what_is_written COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/people/street.py --check)
    # They take seconds, but over a minute where a container reads them from a Windows folder.
    set_tests_properties(book_converter book_builds test_runner PROPERTIES TIMEOUT 300)
    # Real keys in a real window, on a screen of its own that nobody sees. Drawn by the processor.
    find_program(XVFB_RUN xvfb-run)
    find_library(XTST NAMES libXtst.so.6)
    if(XVFB_RUN AND XTST)
        # -d: the X server takes a free number by itself. With -a two tests that begin together get the same screen.
        add_test(NAME own_screens COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/own_screens.py ${XVFB_RUN} -d -s "-screen 0 800x600x24")
        set_tests_properties(own_screens PROPERTIES TIMEOUT 60)
        add_test(NAME space_keys_selftest COMMAND ${XVFB_RUN} -d -s "-screen 0 800x600x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/press_keys_in_space.py $<TARGET_FILE:vkplay> ${TEST_OUT}/runs/space_keys)
        set_tests_properties(space_keys_selftest PROPERTIES TIMEOUT 400)
        # All stations come, in a window as well.
        add_test(NAME space_window_arrives_on_cpu COMMAND ${XVFB_RUN} -d -s "-screen 0 800x600x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/window_arrives_in_space.py $<TARGET_FILE:vkplay> ${TEST_OUT}/runs/space_window_arrives)
        set_tests_properties(space_window_arrives_on_cpu PROPERTIES TIMEOUT 300)
        # Into the workshop by hand, and out again.
        add_test(NAME space_new_pilot_selftest COMMAND ${XVFB_RUN} -d -s "-screen 0 800x600x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/new_pilot_by_hand.py $<TARGET_FILE:vkplay> ${TEST_OUT}/runs/space_new_pilot)
        set_tests_properties(space_new_pilot_selftest PROPERTIES TIMEOUT 400)
        add_test(NAME space_workshop_selftest COMMAND ${XVFB_RUN} -d -s "-screen 0 800x600x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/workshop_by_hand.py $<TARGET_FILE:vkplay> ${TEST_OUT}/runs/space_workshop)
        set_tests_properties(space_workshop_selftest PROPERTIES TIMEOUT 400)
        add_test(NAME keys_selftest COMMAND ${XVFB_RUN} -d -s "-screen 0 800x600x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/press_keys.py $<TARGET_FILE:vkplay> ${CMAKE_SOURCE_DIR}/assets/models/yard/yard.gltf
            ${TEST_OUT}/runs/keys_selftest)
        set_tests_properties(keys_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 300)
        # Textures that arrive while a real window draws, another size, minimised and back.
        add_test(NAME stream_selftest COMMAND ${XVFB_RUN} -d -s "-screen 0 1280x800x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/window_streams.py $<TARGET_FILE:vkplay>
            ${TEST_OUT}/runs/stream_selftest 2 --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf --camera 0.15,1.62,4,0,1 --size 480x300 --set renderer=0 --set stream=1)
        set_tests_properties(stream_selftest PROPERTIES RUN_SERIAL ON TIMEOUT 300)
        # Squares of grass that are chosen too late, while a real window draws. 918: it waits for them.
        foreach(mistake 917 918)
            add_test(NAME grows_selftest_${mistake} COMMAND ${XVFB_RUN} -d -s "-screen 0 800x600x24" ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/window_grows.py $<TARGET_FILE:vkplay>
                ${TEST_OUT}/growing/growing.gltf ${TEST_OUT}/runs/grows_selftest_${mistake} ${mistake})
            set_tests_properties(grows_selftest_${mistake} PROPERTIES RUN_SERIAL ON TIMEOUT 600 FIXTURES_REQUIRED growing_scene)
        endforeach()
        set_tests_properties(grows_selftest_918 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL a frame has waited for whoever chooses the squares")
    endif()
    # What a shader remembers, on shaders small enough to count by hand.
    add_test(NAME live_values COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/measure/test_live.py ${SLANGC})
    # The shaders of the real-time paths, made for the lane with everything on
    # (the sum of its features as --shader-stats shows it): the driver of the RTX
    # 3080 has registers for about 510 bytes a thread. Above 590 of ours it put so
    # much aside that the lane lost a sixth of its speed, and no picture shows that.
    # 622062: the same with leaves that light goes through; 1146350: with hair instead; 3243502: and with things that look used, as in the town.
    # 32238: a lamp is weighed against none; then it was too much.
    # The rays in the air have registers enough since their frame comes from a
    # uniform buffer; behind an address the fog needed 332 bytes, the others 420 and 376.
    # The view rays: with 348 bytes they take 0.65 ms in the open land, with 360, twelve more, 0.90.
    # Glass and water, for the court: 459246 is the pool alone, which fills pictures and has to fit; 197102 bottles and streams, few pixels.
    foreach(case "realtime_paths cs_paths_small 97774 540" "realtime_paths cs_mirrors_small 97774 580" "realtime_paths cs_panes_small 97774 590"
            "realtime_paths cs_paths_small 622062 540" "realtime_paths cs_mirrors_small 622062 580"
            "realtime_paths cs_paths_small 1146350 540" "realtime_paths cs_mirrors_small 1146350 580"
            "realtime_paths cs_paths_small 3243502 540" "realtime_paths cs_mirrors_small 3243502 580"
            "realtime_paths cs_paths_small 32238 540" "fog cs_scatter_small 0 310" "steam cs_steam_light 0 390" "rain cs_rain_light 0 370"
            "traced cs_traced_moving 0 350" "traced cs_traced_moving_wet 0 424"
            "clear_paths cs_clear_small 459246 540" "clear_paths cs_clear_small 197102 690")
        string(REPLACE " " ";" case ${case})
        list(GET case 0 file)
        list(GET case 1 entry)
        list(GET case 2 features)
        list(GET case 3 most)
        add_test(NAME remembered_${entry}_${features} COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/measure/live.py
            ${CMAKE_BINARY_DIR}/shaders/${file}.spv ${entry} ${features} --at-most ${most})
    endforeach()
    set_tests_properties(remembered_cs_paths_small_32238 PROPERTIES PASS_REGULAR_EXPRESSION "TOO MUCH")
    # What an eye sees of a film, on films with known answers. The film tools
    # need numpy and Pillow; without those this test is missing, too.
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy, PIL" RESULT_VARIABLE no_numpy OUTPUT_QUIET ERROR_QUIET)
    if(NOT no_numpy)
        add_test(NAME eye_on_cpu COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/films/test_eye.py)
        set_tests_properties(eye_on_cpu PROPERTIES TIMEOUT 300)
        # What such an eye needs to follow a film of realtime_on_cpu (--film).
        add_test(NAME film_on_cpu COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/films/test_film.py
            $<TARGET_FILE:realtime_on_cpu> $<TARGET_FILE:preview_model> ${CMAKE_SOURCE_DIR}/assets/models/motion_scene.gltf ${TEST_OUT}/film_on_cpu)
        set_tests_properties(film_on_cpu PROPERTIES TIMEOUT 300)
    else()
        message(STATUS "no numpy or no Pillow: the tests eye_on_cpu and film_on_cpu are left out")
    endif()
    # The measuring script, on pictures with known answers. It reads PNG files with Pillow.
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import PIL" RESULT_VARIABLE without_pillow OUTPUT_QUIET ERROR_QUIET)
    if(without_pillow)
        message(STATUS "no Pillow (python -m pip install pillow): the test measure_selftest is left out")
    else()
        add_test(NAME measure_selftest
            COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tools/measure/measure.py selftest --out ${TEST_OUT}/measure)
        set_tests_properties(measure_selftest PROPERTIES TIMEOUT 300)
    endif()
else()
    message(STATUS "no Python 3.9 or newer: the tests book_converter, book_builds and test_runner are left out")
endif()
