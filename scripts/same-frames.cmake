# Does a change to the renderer leave its pictures alone? Renders some short runs of vkplay with two builds and
# compares their last pictures byte for byte. Meant for changes that shall change nothing: code that moves to another file, a
# repair of something else.
#   cmake -DBASE=<before> [-DSCENES=<regex>] [-DBUILD=<folder>] -P scripts/same-frames.cmake
# BASE: another checkout with the same BUILD folder (default build/release or build/linux-release), or a copy of what the
# program needs, made before the change:
#   mkdir build/before; cp -a build/linux-release/{vkplay,shaders,*.so.*} build/before/
#   scripts/dev.sh gpu cmake -DBASE=build/before -P scripts/same-frames.cmake
# Both builds get the same models: those of the checkout before, else ours. The people of the town are there if somebody has
# fetched them. SCENES picks some of the runs by their names.
# BASE=. compares a build with itself. On the RTX 3080 (driver 620.70.06, 2026-12-25) all of them repeat to the last bit, NVIDIA's DLSS and Ray
# Reconstruction included, so no limits are needed: whatever is DIFFERENT comes from the change. Two trials with one constant changed
# by 2 to 5 % were found: the size of the sun (0.53 to 0.54 degrees) in `day` and `changes`, a weight of our denoiser (kPull, 0.2 to 0.21) in
# `skins`, `lane`, `lane_dlss` and `court`. All of it takes one to two and a half minutes.
# Behind Ray Reconstruction a last digit is enough to change most pixels a little: in `town` the way of one mirrored person was added up in another
# order (2026-12-25), and 40 % of the pixels differed by up to 25 steps of 255. Then look at the same run with `upscaler=1`, with `upscaler=0 denoise=0` and with
# `reflections=0`: if those have the same bits, only a guide has changed, and rounding it in both builds tells whether it was more than a last digit.
get_filename_component(root ${CMAKE_CURRENT_LIST_DIR} DIRECTORY)
if(NOT BASE)
    message(FATAL_ERROR "usage: cmake -DBASE=<checkout or build before the change> -P scripts/same-frames.cmake")
endif()
get_filename_component(BASE ${BASE} ABSOLUTE)
if(NOT BUILD)
    set(BUILD build/release)
    if(NOT EXISTS ${root}/${BUILD})
        set(BUILD build/linux-release)
    endif()
endif()
set(after ${root}/${BUILD})
set(before ${BASE}/${BUILD})
set(assets ${BASE}/assets)
if(NOT EXISTS ${before})
    set(before ${BASE})
    set(assets ${root}/assets)
endif()
foreach(build before after)
    if(EXISTS ${${build}}/unfinished)        # new shaders beside an old program: see "GPU safety" in CLAUDE.md
        message(FATAL_ERROR "the last build in ${${build}} failed or is not finished")
    endif()
    find_program(vkplay_${build} vkplay PATHS ${${build}} NO_DEFAULT_PATH REQUIRED)
endforeach()
set(models ${assets}/models)
set(out ${root}/build/same-frames)
file(REMOVE_RECURSE ${out})
file(MAKE_DIRECTORY ${out})
set(ENV{DISABLE_VULKAN_OBS_CAPTURE} 1)
set(different "")

# same(<name> png|pfm <model> <pose> [options]). A .pfm holds the light itself, up to the upscaler and the rain: it shows
# changes that 8 bits would hide. A .png is what one sees, with exposure, bloom and tone mapping.
function(same name kind model pose)
    if(SCENES AND NOT name MATCHES "${SCENES}")
        return()
    endif()
    cmake_path(ABSOLUTE_PATH model BASE_DIRECTORY ${models})
    foreach(build before after)
        execute_process(COMMAND ${vkplay_${build}} --assets ${assets} --model ${model} --camera ${pose} --size 640x360 ${ARGN}
                --screenshot ${out}/${name}_${build}.${kind}
            WORKING_DIRECTORY ${out} OUTPUT_VARIABLE said ERROR_VARIABLE said RESULT_VARIABLE code)
        file(WRITE ${out}/${name}_${build}.txt "${said}")
        if(NOT code EQUAL 0)
            message(FATAL_ERROR "${name}, ${build}: exit code ${code}\n${said}")
        endif()
    endforeach()
    execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${out}/${name}_before.${kind} ${out}/${name}_after.${kind} RESULT_VARIABLE code)
    if(code EQUAL 0)
        message("${name}: the same bits")
    else()
        message("${name}: DIFFERENT")
        set(different "${different} ${name}" PARENT_SCOPE)
    endif()
endfunction()

set(room path_scene.gltf 0,1.5,3.5,0,0)
set(test test_scene.gltf 0,1.5,7,0,0)
set(court showcase/showcase_leaves.gltf 4.2,1.65,3.75,50,-3)
set(lane night_alley/night_alley_walker.gltf 0.1,1.15,4.9,0,-4)
set(street town/town.gltf 38.3,1.6,-51.5,-25,-4)
set(walk --path move:0.01,0,-0.01)
set(court_day --set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=1.5 --set particles=1 --set bloom=0.05)
set(night --set sun_strength=0 --set exposure=1.5 --set bloom=0.05 --set fog=0.04 --set fog_height=6 --set steam=1 --set particles=1 --set wind=1 --set rain=1)
set(lane_night --environment ${models}/night_alley/night_sky.hdr ${night})
set(ours --set upscaler=1 --set scale=0.6)
set(dlss --set upscaler=2 --set quality=3)
set(reconstruction --set upscaler=3 --set quality=3)

# Renderer 0, and the reference.
same(raster png ${test} --frames 4 --set sun_size=0.53 --set shadow_rays=4 --set auto_exposure=1 --set bloom=0.05)
same(raster_lane pfm ${lane} --frames 12 ${walk} ${lane_night} ${ours})
same(reference pfm ${room} --set renderer=1 --set samples=16 --set samples_per_frame=4)
same(reference_court pfm ${court} ${court_day} --set renderer=1 --set fast=1 --set samples=8 --set samples_per_frame=4 --set time=2)
# Paths in real time: our denoiser alone, the exact mean, and with each upscaler.
same(room pfm ${room} --frames 12 ${walk} --set renderer=2 --set sun_size=0.53)
same(sum pfm ${test} --set renderer=2 --set rt_sum=1 --set samples=16)
same(glass png reference/glass.gltf 0,1.2,2.4,0,-8 --frames 12 ${walk} --set renderer=2 ${ours})
same(skins pfm skin_scene.gltf 0,1.3,0.9,0,-6 --frames 12 --set renderer=2 --set sun_size=0.53 --set moving_shadows=1)
same(lane png ${lane} --frames 16 ${walk} ${lane_night} --set renderer=2 ${ours} --set moving_shadows=1 --set time=5 --set time=-1@8)
same(lane_dlss png ${lane} --frames 16 ${walk} ${lane_night} --set renderer=2 ${dlss})
same(lane_reconstruction png ${lane} --frames 32 ${walk} ${lane_night} --set renderer=2 ${reconstruction})
same(court png ${court} --frames 16 ${walk} ${court_day} --set renderer=2 ${ours})
same(court_reconstruction pfm ${court} --frames 32 ${walk} ${court_day} --set renderer=2 ${reconstruction})
same(court_dusk png ${court} --frames 32 ${walk} --set renderer=2 ${reconstruction} --set particles=1 --set bloom=0.05 --set time_of_day=18.6 --set clouds=0.35
    --set exposure=0.8 --set auto_exposure=1 --set exposure_strength=0.5)
same(fresh_paths pfm ${room} --frames 32 ${walk} --set renderer=1 ${reconstruction})
# People, and the G-buffer by view rays.
same(town png ${street} --frames 32 ${walk} --environment ${models}/town/town_sky.hdr ${night} --set people=1 --set renderer=2 ${reconstruction})
# Open land: grass and trees in the wind, air before what is far away, shadows of clouds. The scene is not in Git, so it is made here, by the later build.
if(EXISTS ${after}/make_land AND (NOT SCENES OR "land land_reference" MATCHES "${SCENES}"))
    execute_process(COMMAND ${after}/make_land patch ${out}/patch OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
    set(meadow ${out}/patch/patch.gltf 0,1.7,11,0,2)
    set(june --set wind=1 --set breeze=1.5 --set time_of_day=15.5 --set day_of_year=170 --set clouds=0.4 --set haze=0.6 --set cloud_shadows=1 --set exposure=1)
    same(land png ${meadow} --frames 32 ${walk} ${june} --set renderer=2 ${reconstruction} --set auto_exposure=1)
    same(land_reference pfm ${meadow} ${june} --set renderer=1 --set fast=1 --set samples=4 --set samples_per_frame=2 --set time=3)
endif()
# A day that runs.
same(day pfm ${room} --frames 24 --set renderer=2 ${ours} --set time_of_day=17 --set day_speed=600 --set clouds=0.5)
# Settings that change on the way, through all renderers and upscalers. What was there before is still in the memory of the last ones.
same(changes png ${court} --frames 48 ${walk} --set particles=1 --set renderer=2@3 --set upscaler=1@6 --set scale=0.6@8 --set bloom=0.05@9 --set fog=0.03@10 --set steam=1@11
    --set time_of_day=17.5@12 --set clouds=0.5@14 --set rain=1@16 --set upscaler=2@18 --set quality=3@20 --set renderer=1@22 --set renderer=0@25 --set auto_exposure=1@26 --set upscaler=3@28
    --set renderer=2@30 --set fog=0@32 --set time_of_day=-1@34 --set night=1@36 --set rain=0.3@38 --set waves=0@39 --set moving_shadows=1@40 --set upscaler=1@42)
if(different)
    message(FATAL_ERROR "not the same:${different}. The pictures are in ${out}")
endif()
message("all the same")
