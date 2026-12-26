# Textures that are fetched while one walks (base/texture_stream.h). Included from CMakeLists.txt.
# Without a window every frame waits for what was ordered, so each run has the same pictures. The camera flies for 60 frames through the lane; without an upscaler
# no frame depends on earlier ones, and the last picture shows what the textures of that moment look like.
set(stream_lane --model ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf --camera 0.15,1.62,4,0,1 --size 640x360 --validate --frames 60 --path move:0,0,-0.02
    --set upscaler=0 --set impatient=0)
# First somebody has to have filled the cache.
vkplay_run_test(stream_gpu_never CODE 0 WITHOUT "textures on the way" ARGS ${stream_lane} --set stream=0 --screenshot ${TEST_OUT}/stream_never.png)
vkplay_run_test(stream_gpu_walks CODE 0 REGEX "textures on the way: [1-9][0-9]+ exchanged .* at the end 0 coarser than wanted, 0 levels" ARGS ${stream_lane} --set stream=1
    --screenshot ${TEST_OUT}/stream_walks.png)
# Little room: nobody gets what they want, and all get along.
vkplay_run_test(stream_gpu_little_room CODE 0 REGEX "at the end [0-9]+ coarser than wanted, [1-9] levels less than wanted for all" ARGS ${stream_lane} --set stream=1 --set texture_memory=16
    --screenshot ${TEST_OUT}/stream_little_room.png)
# Files that are gone from the cache while one walks (852): what is there stays, blurred, and the program goes on.
vkplay_run_test(stream_gpu_gone CODE 0 REGEX "could not be fetched and stays as coarse as it is" ARGS ${stream_lane} --set stream=1 --set break=852 --screenshot ${TEST_OUT}/stream_gone.png)
# 854: rays are not told that a texture has another size now. It shows in light that comes from a surface out of the picture.
set(stream_paths ${stream_lane} --size 320x180 --set renderer=2 --set denoise=0)
vkplay_run_test(stream_gpu_not_told CODE 0 ARGS ${stream_paths} --set stream=1 --set break=854 --screenshot ${TEST_OUT}/stream_not_told.png)
vkplay_run_test(stream_gpu_told CODE 0 ARGS ${stream_paths} --set stream=1 --screenshot ${TEST_OUT}/stream_told.png)
vkplay_run_test(stream_gpu_never_by_paths CODE 0 ARGS ${stream_paths} --set stream=0 --screenshot ${TEST_OUT}/stream_never_by_paths.png)
set(stream_runs stream_gpu_walks stream_gpu_little_room stream_gpu_gone stream_gpu_not_told stream_gpu_told stream_gpu_never_by_paths)
set_tests_properties(${stream_runs} PROPERTIES DEPENDS stream_gpu_never)
set_tests_properties(stream_gpu_never ${stream_runs} PROPERTIES FIXTURES_SETUP stream TIMEOUT 240)
# At most so many of 100 pixels differ by more than 3 of 255 (paths: 1, since a hair of difference in a texture sends some of them elsewhere). Not the same bits: a tenth of each thing's area may wear its picture more densely than was asked for.
foreach(pair "walks never same 0.2" "told never_by_paths same 1" "little_room never other 0.2" "gone never other 0.2" "not_told never_by_paths other 1")
    separate_arguments(pair)
    list(GET pair 0 one)
    list(GET pair 1 two)
    list(GET pair 2 want)
    list(GET pair 3 allowed)
    add_test(NAME stream_gpu_${one}_is_${want} COMMAND check_path surfaces ${TEST_OUT}/stream_${one}.png ${TEST_OUT}/stream_${two}.png ${allowed})
    set_tests_properties(stream_gpu_${one}_is_${want} PROPERTIES FIXTURES_REQUIRED stream)
    if(want STREQUAL "other")
        set_tests_properties(stream_gpu_${one}_is_${want} PROPERTIES PASS_REGULAR_EXPRESSION "pictures WRONG")
    endif()
endforeach()

# The very first start, with nothing in the cache: textures are shown uncompressed, and each is exchanged as soon as its compressed file is there. At the end it looks as if
# they had been there from the start. The other run says stream=3, as everybody does who says nothing: without a window that means no stream, so that pictures stay the same. (The large blue cloth hangs in the middle: at the edge of a picture things are drawn larger than their distance says, and it would be a little coarse.)
set(first_start --model ${CMAKE_SOURCE_DIR}/assets/models/showcase/showcase.gltf --camera 4.2,1.65,3.75,10,-3 --size 160x90 --validate --frames 40 --set upscaler=0 --textures first_cache)
add_test(NAME stream_first_nothing_there COMMAND ${CMAKE_COMMAND} -E rm -rf ${TEST_OUT}/runs/stream_gpu_first/first_cache)
vkplay_run_test(stream_gpu_first CODE 0 REGEX "31 of them not compressed yet.*exchanged .31 of them were uncompressed.* at the end 0 coarser" WITHOUT "could not be fetched" ARGS ${first_start}
    --set impatient=1 --set stream=1 --set waves=0 --screenshot ${TEST_OUT}/stream_first.png)
vkplay_run_test(stream_gpu_as_ever CODE 0 WITHOUT "textures on the way" ARGS ${first_start} --frames 3 --set impatient=0 --set stream=3 --set waves=0 --screenshot ${TEST_OUT}/stream_as_ever.png)
set_tests_properties(stream_first_nothing_there PROPERTIES FIXTURES_SETUP stream_nothing)
set_tests_properties(stream_gpu_first PROPERTIES FIXTURES_REQUIRED stream_nothing)
set_tests_properties(stream_gpu_first stream_gpu_as_ever PROPERTIES FIXTURES_SETUP stream_first TIMEOUT 240)
add_test(NAME stream_gpu_first_is_as_ever COMMAND check_path surfaces ${TEST_OUT}/stream_first.png ${TEST_OUT}/stream_as_ever.png 0.2)
set_tests_properties(stream_gpu_first_is_as_ever PROPERTIES FIXTURES_REQUIRED stream_first)
