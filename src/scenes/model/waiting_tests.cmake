# What waits for what. Passes that need nothing of each other run side by side (the
# paths and the light in steam, rain and fog), and one barrier stands behind them. A missing
# barrier shows in no picture as long as the card happens to be done in time. So
# validation looks here at everything that shaders write and others read: the night
# lane with all that moves, falls and glows, in each way to light it.
set(waiting_lane --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_walker.gltf --environment ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_sky.hdr
    --camera 0.1,1.15,4.9,0,-4 --size 320x186 --frames 4 --set sun_strength=0 --set exposure=1.5 --set bloom=0.05 --set auto_exposure=1 --set local_tone=0.5 --set tone_by_sun=0 --set white_balance=0.4
    --set fog=0.04 --set steam=1 --set rain=1 --set moving_shadows=1
    --set particles=1 --set time=3.2 --set time=-1@1)       # a sign fails in the fourth frame, and throws sparks
foreach(way raster:0:1:1:0 own:2:1:1:0 plain:2:0:0:0 reconstructed:2:3:1:0 view_rays:2:1:1:1)
    string(REPLACE ":" ";" way ${way})
    list(GET way 0 name)
    list(GET way 1 renderer)
    list(GET way 2 upscaler)
    list(GET way 3 denoise)
    list(GET way 4 view_rays)
    if(upscaler EQUAL 3 AND NOT VKPLAY_DLSS_RR)
        continue()
    endif()
    vkplay_run_test(waiting_gpu_${name} CODE 0 ARGS ${waiting_lane} --set renderer=${renderer} --set upscaler=${upscaler} --set denoise=${denoise} --set view_rays=${view_rays}
        --validate-shaders --screenshot ${TEST_OUT}/waiting_gpu_${name}.png)
    set_tests_properties(waiting_gpu_${name} PROPERTIES RUN_SERIAL ON TIMEOUT 120)
endforeach()

# How far coarse things lie below their smooth surface is found out between the G-buffer and whoever lights it (find_rise.h): only where the sun shines.
# (That the light waits for it cannot be asked here: both write the same image, and validation takes that for work side by side, validation_is_side_by_side.)
foreach(way raster:0:1:0 own:2:1:0 reconstructed:2:3:0 view_rays:2:1:1)
    string(REPLACE ":" ";" way ${way})
    list(POP_FRONT way name renderer upscaler view_rays)
    if(upscaler EQUAL 3 AND NOT VKPLAY_DLSS_RR)
        continue()
    endif()
    vkplay_run_test(waiting_gpu_round_${name} CODE 0 ARGS --model ${REFERENCE_MODELS}/round.gltf --camera -1.75,1.2,1.95,-42,-15 --size 320x186 --frames 4
        --set renderer=${renderer} --set upscaler=${upscaler} --set view_rays=${view_rays} --validate-shaders --screenshot ${TEST_OUT}/waiting_gpu_round_${name}.png)
    set_tests_properties(waiting_gpu_round_${name} PROPERTIES RUN_SERIAL ON TIMEOUT 120)
endforeach()
# 341: the picture is put together before its light is there. The frame is refused
# before it gets to the card.
vkplay_run_test(waiting_gpu_break_341 CODE 1 REGEX "READ_AFTER_WRITE hazard" ARGS --scene model --size 160x96 --frames 2 --set renderer=2 --set denoise=0
    --set fog=0.1 --set break=341 --validate-shaders --screenshot ${TEST_OUT}/waiting_gpu_break_341.png)
# 366: view rays do not wait for the top level that they search.
vkplay_run_test(waiting_gpu_break_366 CODE 1 REGEX "READ_AFTER_WRITE hazard" ARGS --model ${CMAKE_SOURCE_DIR}/assets/models/moving_scene.gltf --size 160x96 --frames 2
    --set view_rays=1 --set break=366 --validate-shaders --screenshot ${TEST_OUT}/waiting_gpu_break_366.png)
