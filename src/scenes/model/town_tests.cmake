# The quarter around the lane (tools/town) on the graphics card. Its files are checked by check_town, without one.
# Included from CMakeLists.txt after view_rays_tests.cmake.
set(town ${CMAKE_SOURCE_DIR}/assets/models/town)
set(town_night --model ${town}/town.gltf --environment ${town}/town_sky.hdr --set sun_strength=0 --set exposure=1.5 --set renderer=2 --set upscaler=1 --set scale=0.6
    --set fog=0.04 --set fog_height=6 --set steam=1 --set rain=1)

# Everything at once, from the street and over the roofs: no warning of ours (those of Vulkan's loader begin with "vulkan:"), and nothing
# that the validation layers object to.
foreach(case "street:8,1.6,-18.7,-90,3:move:0.03,0,0" "square:26,1.7,-19,-60,6:turn:1" "roofs:38,15,-60,170,-13:move:0,0,0.05")
    string(REGEX MATCH "^([a-z]+):([^:]+):(.*)$" _ ${case})
    set(test town_gpu_${CMAKE_MATCH_1})
    vkplay_run_test(${test} CODE 0 WITHOUT "\\[warn\\] +[^v ]|while a picture waits" ARGS ${town_night} --validate --camera ${CMAKE_MATCH_2} --path ${CMAKE_MATCH_3} --size 640x360 --frames 16
        --screenshot ${TEST_OUT}/${test}.png)
    set_tests_properties(${test} PROPERTIES TIMEOUT 180)
endforeach()
# The end of the world makes neither the rain's squares nor the lamps' regions coarser (mistake 460 for the first).
vkplay_run_test(town_gpu_fine_tables CODE 0 REGEX "regions of 6\\.[0-9]+ m.*rain over [0-9]+ x 1024 squares of 0\\.2" ARGS ${town_night} --camera 8,1.6,-18.7,-90,3 --size 160x90 --frames 1
    --screenshot ${TEST_OUT}/town_gpu_fine_tables.png)
vkplay_run_test(town_gpu_fine_tables_break_460 CODE 0 WITHOUT "squares of 0\\.2" ARGS ${town_night} --set break=460 --camera 8,1.6,-18.7,-90,3 --size 160x90 --frames 1
    --screenshot ${TEST_OUT}/town_gpu_fine_tables_break_460.png)
set_tests_properties(town_gpu_fine_tables town_gpu_fine_tables_break_460 PROPERTIES TIMEOUT 120)
# The light of bulbs in the mist over the square, and nothing else that lights it, after ten frames. It comes in puffs, which one more pass
# of the blur spreads. With as many passes as in the lane (553) it is farther from what four times the lamps show after 64 frames.
set(town_mist --model ${town}/town.gltf --camera 26,1.7,-19,-60,12 --size 480x270 --set light_regions=1 --set shadow_rays=0 --set sun_strength=0 --set sky=0 --set fog=0.04 --set fog_height=6)
vkplay_run_test(town_gpu_mist CODE 0 ARGS ${town_mist} --frames 10 --screenshot ${TEST_OUT}/town_gpu_mist.pfm)
vkplay_run_test(town_gpu_mist_break_553 CODE 0 ARGS ${town_mist} --frames 10 --set break=553 --screenshot ${TEST_OUT}/town_gpu_mist_break_553.pfm)
vkplay_run_test(town_gpu_mist_right CODE 0 ARGS ${town_mist} --frames 64 --set fog_frames=64 --set fog_lamps=32 --set break=553 --screenshot ${TEST_OUT}/town_gpu_mist_right.pfm)
set_tests_properties(town_gpu_mist town_gpu_mist_break_553 town_gpu_mist_right PROPERTIES RUN_SERIAL ON TIMEOUT 300 FIXTURES_SETUP town_gpu_mist)
add_test(NAME town_gpu_mist_is_calm COMMAND compare_light ${TEST_OUT}/town_gpu_mist.pfm ${TEST_OUT}/town_gpu_mist_right.pfm --mean-within 0.02
    --better-than ${TEST_OUT}/town_gpu_mist_break_553.pfm 0.85)
set_tests_properties(town_gpu_mist_is_calm PROPERTIES FIXTURES_REQUIRED town_gpu_mist)
# What rays find is what is drawn, among wet streets and over the roofs.
view_rays(town_street 8 town/town 8,1.6,-18.7,-90,3 time=5 rain=1)
view_rays(town_roofs 8 town/town 38,15,-60,170,-13 time=5 rain=1)
