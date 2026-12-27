# A lake (base/lake.h) in the whole renderer. Its parts are tested alone: wind_waves_on_cpu and gpu_wind_waves (the waves), lake_on_cpu (what a pixel shows, the wet edge), water_on_cpu (water.txt).
# The scene is pond.gltf: ground that goes down into the water, stones, and a far shore of two colours.
set(pond ${CMAKE_SOURCE_DIR}/assets/models/pond/pond.gltf)
set(pond_day --model ${pond} --size 320x180 --set day_of_year=170 --set day_speed=0 --set haze=0.3 --set exposure=1 --set time=2)
# With the sun behind the camera there is no glitter; and with it before it.
set(pond_from_sun ${pond_day} --set time_of_day=15.5 --camera 0,1.6,3,-10,-9)
set(pond_to_sun ${pond_day} --set time_of_day=17.5 --camera 0,1.6,3,58,-9)

function(pond_run name)
    vkplay_run_test(lake_gpu_${name} CODE 0 ARGS ${ARGN} --screenshot ${TEST_OUT}/lake_gpu_${name}.pfm)
    set_tests_properties(lake_gpu_${name} PROPERTIES FIXTURES_SETUP lake_gpu_${name} TIMEOUT 180)
endfunction()
function(pond_compare name with)
    add_test(NAME lake_gpu_${name}_is_right COMMAND compare_light ${TEST_OUT}/lake_gpu_${name}.pfm ${TEST_OUT}/lake_gpu_${with}.pfm --exposure -10 ${ARGN})
    set_tests_properties(lake_gpu_${name}_is_right PROPERTIES FIXTURES_REQUIRED "lake_gpu_${name};lake_gpu_${with}")
endfunction()

# The light of the water without its finest waves, added up over many frames, against the path tracer. 1003: stones stay dry in it.
# Seen: error 6.0 and +1.7 % of light; with 1003 24.4 and +26 %. What is left sits at the foot of the far wall, not in the water: bounced rays do not see water, but the bright ground below it.
pond_run(truth ${pond_from_sun} --set renderer=1 --set fast=0 --set bounces=4 --set samples=2048 --set samples_per_frame=32)
pond_run(sum ${pond_from_sun} --set renderer=2 --set rt_sum=1 --set samples=256)
pond_run(sum_1003 ${pond_from_sun} --set renderer=2 --set rt_sum=1 --set samples=256 --set break=1003)
pond_compare(sum truth --at-most 9 --mean-within 0.03)
pond_compare(sum_1003 truth --at-most 9 --mean-within 0.03)
set_tests_properties(lake_gpu_sum_1003_is_right PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# The finished picture towards the sun: as much light as in the truth, glitter included. 1005: none.
pond_run(truth_sun ${pond_to_sun} --set renderer=1 --set fast=0 --set bounces=4 --set samples=2048 --set samples_per_frame=32)
pond_run(sun ${pond_to_sun} --set renderer=2 --set upscaler=0 --frames 90)
pond_run(sun_1005 ${pond_to_sun} --set renderer=2 --set upscaler=0 --frames 90 --set break=1005)
pond_compare(sun truth_sun --mean-within 0.04)
pond_compare(sun_1005 truth_sun --mean-within 0.04)
set_tests_properties(lake_gpu_sun_1005_is_right PROPERTIES PASS_REGULAR_EXPRESSION "light WRONG")

# Nothing for validation to say, neither with the network nor when the size of the picture changes on the way.
pond_run(validated ${pond_to_sun} --validate --validate-shaders --set renderer=2 --set upscaler=3 --set quality=3 --set quality=1@4 --frames 8)
