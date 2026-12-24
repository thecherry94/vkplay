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
# What rays find is what is drawn, among wet streets and over the roofs.
view_rays(town_street 8 town/town 8,1.6,-18.7,-90,3 time=5 rain=1)
view_rays(town_roofs 8 town/town 38,15,-60,170,-13 time=5 rain=1)
