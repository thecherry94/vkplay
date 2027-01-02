# Small programs that produce files we commit. Not part of the renderer.
add_executable(make_uv_grid make_uv_grid.cpp)
target_link_libraries(make_uv_grid PRIVATE vkplay_warnings stb)

# assets/models/test_scene.*
add_executable(make_test_model make_test_model.cpp)
target_link_libraries(make_test_model PRIVATE vkplay_base stb)

# assets/models/shadow_scene.*
add_executable(make_shadow_scene make_shadow_scene.cpp)
target_link_libraries(make_shadow_scene PRIVATE vkplay_base stb)

# assets/models/path_scene.*
add_executable(make_path_scene make_path_scene.cpp)
target_link_libraries(make_path_scene PRIVATE vkplay_base)

# Numbers about glTF files: counts, loading time, how tangents compare.
add_executable(model_stats model_stats.cpp)
target_link_libraries(model_stats PRIVATE vkplay_base)

# What opening a scene costs the processor, step by step.
add_executable(opening_times opening_times.cpp)
target_link_libraries(opening_times PRIVATE vkplay_base)
# Many threads work on the same tables: whoever comes first must not matter. And 64 lanes must
# not take the rain 64 times as long (19 times before 2026-12-24, now 5).
set(OPENED ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_walker.gltf)
add_test(NAME opening_is_steady COMMAND opening_times ${OPENED} --copies 9 --repeat 4)
add_test(NAME opening_grows_slowly COMMAND opening_times ${OPENED} --copies 64 --at-most 10)
set_tests_properties(opening_is_steady opening_grows_slowly PROPERTIES TIMEOUT 180)

# What the loader makes of a file, as sums: tools/measure/same_models.py compares two builds.
add_executable(model_sums model_sums.cpp)
target_link_libraries(model_sums PRIVATE vkplay_base)

# What scene data weighs on the GPU, and what packing it costs in precision.
add_executable(data_stats data_stats.cpp)
target_link_libraries(data_stats PRIVATE vkplay_base bc7enc)

# assets/models/showcase: "the dyer's court", our own scene for pictures.
add_executable(make_showcase make_showcase.cpp model_file.cpp mesh_builder.cpp showcase_textures.cpp paint.cpp)
target_link_libraries(make_showcase PRIVATE vkplay_base stb)

# assets/models/night_alley: "the umbrella mender's lane", our second scene.
add_executable(make_night_alley night_alley/main.cpp night_alley/materials.cpp night_alley/common.cpp night_alley/textures.cpp night_alley/street.cpp
    night_alley/houses.cpp night_alley/shops.cpp night_alley/signs.cpp night_alley/things.cpp night_alley/crates.cpp night_alley/umbrella.cpp night_alley/wind.cpp night_alley/walker.cpp night_alley/raincoat.cpp
    night_alley/person_walks.cpp night_alley/oilskin.cpp person.cpp cloth.cpp cloth_joints.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(make_night_alley PRIVATE vkplay_base stb ufbx)

# assets/models/town: the quarter around that lane, out of its parts and new ones.
add_executable(make_town town/main.cpp town/shapes.cpp town/pictures.cpp town/windows.cpp town/fronts.cpp town/signs.cpp town/roofs.cpp town/houses.cpp town/streets.cpp town/places.cpp town/small.cpp
    night_alley/common.cpp night_alley/materials.cpp night_alley/crates.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(make_town PRIVATE vkplay_base stb)

# The land: a meadow, trees, hills. Not in Git; scripts/show.sh and the tests have it made.
add_executable(make_land land/main.cpp land/shapes.cpp land/trees.cpp land/meadow.cpp land/clumps.cpp land/crops.cpp land/growing.cpp land/growth.cpp land/track.cpp land/canvas.cpp land/floors.cpp land/pictures.cpp land/relief.cpp land/ground.cpp land/fields.cpp land/places.cpp land/woods.cpp land/valley.cpp land/road.cpp land/parts.cpp land/houses.cpp land/around.cpp land/church.cpp land/yards.cpp land/outskirts.cpp land/world.cpp land/lake.cpp land/farm.cpp land/house_pictures.cpp land/trial.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(make_land PRIVATE vkplay_base stb)

add_executable(check_land check_land.cpp scene_checks.cpp mesh_builder.cpp ray_scene.cpp)
target_link_libraries(check_land PRIVATE vkplay_base)
if(CMAKE_BUILD_TYPE STREQUAL "Release")         # without optimisation it takes minutes
    set(land ${CMAKE_BINARY_DIR}/land)
    file(MAKE_DIRECTORY ${TEST_OUT}/runs/land)
    add_test(NAME land_is_made COMMAND make_land fresh ${land})
    set_tests_properties(land_is_made PROPERTIES FIXTURES_SETUP land PROCESSORS 8 TIMEOUT 300)
    add_test(NAME land_scene COMMAND check_land ${land}/land.gltf)
    # Holes and doubles in the carpet, trees in the air, a rock in the way, crowns that get thin with distance, too many triangles, walls inside out, grains that hang on nothing;
    # a stone in the air, one inside another, a bale on the track, fields that are green sheets, leaves without a stalk, a road that the ground comes through, and wheat on it.
    # In the hamlet: wheat in a yard, a bench in the air, a window without its wall, and a gate that is shut across the way.
    foreach(damage gap twice floats blocked thin heavy inside_out loose stone_up stones_meet stumble bare no_twig sunk overgrown sown hangs no_wall gate_shut)
        add_test(NAME land_check_catches_${damage} COMMAND check_land ${land}/land.gltf --catch ${damage})
        list(APPEND land_checks land_check_catches_${damage})
    endforeach()
    # The same land with a lake in its valley (land/lake.cpp).
    add_test(NAME lake_land_is_made COMMAND make_land lake ${CMAKE_BINARY_DIR}/lake)
    set_tests_properties(lake_land_is_made PROPERTIES FIXTURES_SETUP lake_land PROCESSORS 8 TIMEOUT 400)
    # Three bare spots of half a metre beside the hamlet's road are known; whatever else the check finds is new.
    add_test(NAME lake_land_scene COMMAND check_land ${CMAKE_BINARY_DIR}/lake/land.gltf)
    set_tests_properties(lake_land_scene PROPERTIES FIXTURES_REQUIRED lake_land PASS_REGULAR_EXPRESSION " [0-3] problems" FAIL_REGULAR_EXPRESSION "\\[error\\] ([^a]|a[^ ]|a [^h])")
    # Into the hamlet on foot, through both gates of a garden to the door of the church; and its two cats.
    add_test(NAME land_on_foot COMMAND check_walk ${land}/land.gltf walk=${land}/hamlet.txt)
    add_test(NAME land_cats COMMAND check_people ${land}/land.gltf seconds=70)
    # Nobody compares it with a committed file, so it is made twice.
    add_test(NAME land_is_made_the_same COMMAND ${CMAKE_COMMAND} -DMAKER=$<TARGET_FILE:make_land> -DLAND=${land} -DOUT=${CMAKE_BINARY_DIR}/land_again -P ${CMAKE_SOURCE_DIR}/tests/land_again.cmake)
    set_tests_properties(land_scene land_on_foot land_cats ${land_checks} land_is_made_the_same PROPERTIES FIXTURES_REQUIRED land WORKING_DIRECTORY ${TEST_OUT}/runs/land PROCESSORS 4 TIMEOUT 300)
endif()

add_executable(check_town check_town.cpp scene_checks.cpp mesh_builder.cpp ray_scene.cpp)
target_link_libraries(check_town PRIVATE vkplay_base)
set(town ${CMAKE_SOURCE_DIR}/assets/models/town)
file(MAKE_DIRECTORY ${TEST_OUT}/runs/town)
add_test(NAME town_scene COMMAND check_town ${town}/town.gltf WORKING_DIRECTORY ${TEST_OUT}/runs/town)
set_tests_properties(town_scene PROPERTIES TIMEOUT 300)
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(damage texture lamp inside_out coplanar leak blocked twins flicker heavy lids seam blank bare kerb way face prints)
        add_test(NAME town_check_catches_${damage} COMMAND check_town ${town}/town.gltf --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/town)
        set_tests_properties(town_check_catches_${damage} PROPERTIES TIMEOUT 300)
    endforeach()
endif()
# The committed files are what the program writes, byte for byte, if GCC has compiled it; other compilers' differ in details.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_BUILD_TYPE STREQUAL "Release")
    add_test(NAME town_is_what_is_written COMMAND ${CMAKE_COMMAND} -DMAKER=$<TARGET_FILE:make_town> -DLANE=${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley_walker.gltf
        -DTOWN=${town} -DOUT=${CMAKE_SOURCE_DIR}/assets/models/.town_again -P ${CMAKE_SOURCE_DIR}/tests/town_again.cmake)
    set_tests_properties(town_is_what_is_written PROPERTIES TIMEOUT 120)
endif()

# People for the streets, from files of others (scripts/fetch-people.cmake), and our umbrellas.
add_executable(make_people people/main.cpp people/bodies.cpp people/folds.cpp people/hair.cpp people/relief.cpp people/soles.cpp ray_scene.cpp night_alley/common.cpp night_alley/umbrella.cpp person.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(make_people PRIVATE vkplay_base stb ufbx)
# assets/models/cat: a cast of one, all our own.
add_executable(make_cat cat/main.cpp night_alley/common.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(make_cat PRIVATE vkplay_base stb)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_BUILD_TYPE STREQUAL "Release")
    add_test(NAME cat_is_what_is_written COMMAND ${CMAKE_COMMAND} -DMAKER=$<TARGET_FILE:make_cat> -DMODELS=${CMAKE_SOURCE_DIR}/assets/models
        -DOUT=${TEST_OUT}/runs/cat_again -P ${CMAKE_SOURCE_DIR}/tests/cat_again.cmake)
endif()

# assets/sounds.
add_executable(make_sounds make_sounds.cpp)
target_link_libraries(make_sounds PRIVATE vkplay_game)

# assets/models/space: plain shapes for a fight in space. The last digits differ between compilers, the committed files come from GCC.
add_executable(make_space_shapes make_space_shapes.cpp model_file.cpp mesh_builder.cpp)
target_link_libraries(make_space_shapes PRIVATE vkplay_base)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_BUILD_TYPE STREQUAL "Release")
    add_test(NAME space_shapes_are_what_is_written COMMAND ${CMAKE_COMMAND} -DMAKER=$<TARGET_FILE:make_space_shapes> "-DFILES=shapes.gltf;shapes.bin" -DCOMMITTED=${CMAKE_SOURCE_DIR}/assets/models/space
        -DOUT=${TEST_OUT}/runs/space_again -P ${CMAKE_SOURCE_DIR}/tests/again.cmake)
endif()

add_executable(check_people check_people.cpp held_things.cpp ray_scene.cpp)
target_link_libraries(check_people PRIVATE vkplay_base)
# Everybody in the town, for as long as it takes until all of them have met in every way there is. Without the people of
# others (scripts/fetch-people.cmake) only the cats are followed. And nobody may see the same face twice: not where one stands most (where the walk by day begins, both ends of the
# long street, the square, the end of the lane), nor anywhere on the way through the long street and across the square.
set(town_places from=36.9,1.62,-43 from=38,1.62,-36 from=38,1.62,-92 from=34.6,1.64,-12 from=0.15,1.55,-8.4
    from=38,1.62,-52 from=38,1.62,-61 from=38,1.62,-70 from=38,1.62,-79 from=38,1.62,-27 from=44,1.62,-22 from=28,1.62,-19 from=14,1.62,-19 from=0.2,1.62,-16)
foreach(weather dry rain)
    string(COMPARE EQUAL ${weather} rain rains)
    add_test(NAME people_town_${weather} COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf seconds=500 rain=${rains} ${town_places})
    set_tests_properties(people_town_${weather} PROPERTIES TIMEOUT 900 PROCESSORS 4)
endforeach()
# Somebody stands in their way, at 200 places: they go round him or wait, and never through a wall or each other (base/going_round.h). And he pushes against
# somebody for five seconds: they do not stand face to face for longer than three. 907: nobody asks whether there is room, 909: nobody steps aside or back.
add_test(NAME people_town_standing COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf standing=200)
add_test(NAME people_town_standing_break_907 COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf standing=60 break=907)
add_test(NAME people_town_standing_break_909 COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf standing=60 break=909)
set_tests_properties(people_town_standing people_town_standing_break_907 people_town_standing_break_909 PROPERTIES TIMEOUT 600 PROCESSORS 4)
set_tests_properties(people_town_standing_break_909 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*they stand still for")
set_tests_properties(people_town_standing_break_907 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL somebody stands at")
# He runs straight at somebody, with the walker that the program has (base/walker.h): is he past them soon? 913: he only slides along whoever is in his way.
foreach(ways 0 1)
    add_test(NAME walk_into_people_${ways} COMMAND check_walk ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf people=1 into=60 make_way=${ways})
endforeach()
add_test(NAME walk_into_people_break_913 COMMAND check_walk ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf people=1 into=60 make_way=1 break=913)
set_tests_properties(walk_into_people_0 walk_into_people_1 walk_into_people_break_913 PROPERTIES TIMEOUT 900)
set_tests_properties(walk_into_people_break_913 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL runs, people step aside")
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/downloaded/people/people.gltf)
    set_tests_properties(walk_into_people_0 walk_into_people_1 walk_into_people_break_913 PROPERTIES DISABLED ON)
endif()
# 901: the feet of those who sit on high stools hang in the air.
add_test(NAME people_town_break_901 COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf seconds=5 break=901)
set_tests_properties(people_town_break_901 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*the ground is [0-9]+ mm lower than a foot believes" TIMEOUT 300)
# 626: women hold their umbrellas as they were recorded, with the stick through the head as soon as they look to that side.
# 629: their hair mirrors like skin.
add_test(NAME people_held_break_626 COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf seconds=60 only_held=1 rain=1 break=626)
set_tests_properties(people_held_break_626 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*as close as [0-9] mm to '[a-z_]* head'" TIMEOUT 300)
add_test(NAME people_hair_break_629 COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf seconds=1 only_held=1 break=629)
set_tests_properties(people_hair_break_629 PROPERTIES PASS_REGULAR_EXPRESSION "FAIL [0-9]+ parts of people are hair" TIMEOUT 300)
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/downloaded/people/people.gltf)
    set_tests_properties(people_town_standing_break_907 people_town_standing_break_909 people_town_break_901 people_held_break_626 people_hair_break_629 PROPERTIES DISABLED ON)
endif()
# Faces (base/people.h, base/glances.h) have only the people of others. 620: whoever walks has a mask, 621: all of them blink at once,
# 622: heads follow somebody all around, 623: they turn as quickly as eyes.
foreach(mistake "620; 0[.]0 blinks a minute" "621;blink in step" "622;until 1[0-9][0-9] degrees to the side" "623;the head jerks by 1[0-9]")
    list(POP_BACK mistake says)
    add_test(NAME people_faces_break_${mistake} COMMAND check_people ${CMAKE_SOURCE_DIR}/assets/models/town/town.gltf seconds=120 only_faces=1 break=${mistake})
    set_tests_properties(people_faces_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*${says}" TIMEOUT 300)
    if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/downloaded/people/people.gltf)
        set_tests_properties(people_faces_break_${mistake} PROPERTIES DISABLED ON)
    endif()
endforeach()

# What it needs for a person made by others: cloth, joints for it, and a reader for their files.
add_executable(test_cloth tests/test_cloth.cpp cloth.cpp cloth_joints.cpp)
target_link_libraries(test_cloth PRIVATE vkplay_base)
add_test(NAME cloth COMMAND test_cloth)
# The raincoat that is cut from it (night_alley/oilskin.h).
add_executable(test_oilskin tests/test_oilskin.cpp night_alley/oilskin.cpp night_alley/common.cpp model_file.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(test_oilskin PRIVATE vkplay_base stb)
add_test(NAME oilskin COMMAND test_oilskin ${TEST_OUT}/oilskin)
add_executable(test_person tests/test_person.cpp person.cpp mesh_builder.cpp)
target_link_libraries(test_person PRIVATE vkplay_base ufbx)
# Finding hair in a photograph of a head (people/hair.h).
add_executable(test_hair tests/test_hair.cpp people/hair.cpp mesh_builder.cpp)
target_link_libraries(test_hair PRIVATE vkplay_base)
add_test(NAME people_hair COMMAND test_hair)
# Children who move like grown-ups, and thick soles (people/bodies.h).
add_executable(test_bodies tests/test_bodies.cpp people/bodies.cpp person.cpp mesh_builder.cpp)
target_link_libraries(test_bodies PRIVATE vkplay_base ufbx)
add_test(NAME people_bodies COMMAND test_bodies)
foreach(mistake "903;as long as a child's bones" "904;deeper than allowed")
    list(POP_BACK mistake says)
    add_test(NAME people_bodies_break_${mistake} COMMAND test_bodies ${mistake})
    set_tests_properties(people_bodies_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*${says}")
endforeach()
# Folds in the shape of clothes (people/folds.h). 636: a relief that is upside down is believed, 637: the two sides of a seam are cut differently, 638: a skirt
# comes through the jacket, 639: the two sides of a seam count as layers, 640: shoes become round.
add_executable(test_folds tests/test_folds.cpp people/folds.cpp people/relief.cpp ray_scene.cpp mesh_builder.cpp paint.cpp)
target_link_libraries(test_folds PRIVATE vkplay_base stb)
add_test(NAME people_folds COMMAND test_folds)
foreach(mistake "636;put right" "637;no gap at the seam" "638;comes out through the jacket" "639;sewn together are taken for" "640;corners of a boot")
    list(POP_BACK mistake says)
    add_test(NAME people_folds_break_${mistake} COMMAND test_folds ${mistake})
    set_tests_properties(people_folds_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "FAIL[^\n]*${says}")
endforeach()
# The same for the clothes of all bodies in all movements, if the library is there (scripts/fetch-people.cmake); three minutes of processor time.
add_test(NAME people_folds_in_all_movements COMMAND make_people ${CMAKE_SOURCE_DIR}/assets/downloaded/rocketbox none folds=all)
foreach(mistake "636;man_vest;WARNING: and stay so" "638;man_hood;comes through is [0-9.]+ mm[^\n]*WARNING")
    list(POP_BACK mistake says)
    list(POP_BACK mistake who)
    add_test(NAME people_folds_in_all_movements_break_${mistake} COMMAND make_people ${CMAKE_SOURCE_DIR}/assets/downloaded/rocketbox none folds=${who} break=${mistake})
    set_tests_properties(people_folds_in_all_movements_break_${mistake} PROPERTIES PASS_REGULAR_EXPRESSION "${says}")
    list(APPEND in_all_movements people_folds_in_all_movements_break_${mistake})
endforeach()
set_tests_properties(people_folds_in_all_movements ${in_all_movements} PROPERTIES PROCESSORS 6 TIMEOUT 1200)
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/downloaded/rocketbox/movements OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set_tests_properties(people_folds_in_all_movements ${in_all_movements} PROPERTIES DISABLED ON)
endif()
add_test(NAME person COMMAND test_person ${TEST_OUT}/runs/person)
set_tests_properties(cloth person PROPERTIES TIMEOUT 120)

# Rays on the processor, for the programs below: repeated things kept once or not.
add_executable(test_ray_scene tests/test_ray_scene.cpp ray_scene.cpp mesh_builder.cpp)
target_link_libraries(test_ray_scene PRIVATE vkplay_base)
add_test(NAME ray_scene COMMAND test_ray_scene ${CMAKE_SOURCE_DIR}/assets/models/night_alley/night_alley.gltf)
set_tests_properties(ray_scene PROPERTIES TIMEOUT 120)

# A picture of any glTF file without a GPU, for building scenes.
add_executable(check_walk check_walk.cpp felt_scene.cpp ray_scene.cpp)
target_link_libraries(check_walk PRIVATE vkplay_base)
target_compile_definitions(check_walk PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
add_executable(test_world_rays tests/test_world_rays.cpp felt_scene.cpp ray_scene.cpp)
target_link_libraries(test_world_rays PRIVATE vkplay_base)
add_dependencies(test_world_rays base_shaders)

add_executable(preview_model preview_model.cpp ray_scene.cpp)
target_link_libraries(preview_model PRIVATE vkplay_base)
target_compile_definitions(preview_model PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")

# A world out of several files: three quarters of the town in the land. Made here, never committed. What the check looks at is where the town ends.
add_executable(check_world check_world.cpp ray_scene.cpp)
target_link_libraries(check_world PRIVATE vkplay_base)
target_compile_definitions(check_world PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(world ${CMAKE_BINARY_DIR}/world)
    set(lanes ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
    file(MAKE_DIRECTORY ${TEST_OUT}/runs/world)
    add_test(NAME world_land_is_made COMMAND make_land world ${world})
    set_tests_properties(world_land_is_made PROPERTIES FIXTURES_SETUP world_land PROCESSORS 8 TIMEOUT 300)
    foreach(number 1 2 3)
        set(lane night_alley)
        if(number EQUAL 1)
            set(lane night_alley_walker)
        endif()
        add_test(NAME world_quarter_${number}_is_made COMMAND make_town --world ${lanes}/${lane}.gltf ${CMAKE_SOURCE_DIR}/assets/models/town ${world} ${number})
        set_tests_properties(world_quarter_${number}_is_made PROPERTIES FIXTURES_SETUP world FIXTURES_REQUIRED world_land)
    endforeach()
    # Whoever walks there has room to go round somebody: the map that people.txt names came along.
    foreach(file people.txt free_ground.png)
        add_test(NAME world_has_${file} COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_SOURCE_DIR}/assets/models/town/${file} ${world}/${file})
        set_tests_properties(world_has_${file} PROPERTIES FIXTURES_REQUIRED "world;world_land")
    endforeach()
    add_test(NAME world_edge COMMAND check_world ${world}/world.txt)
    # The road deeper than the street, no gravel, gravel with a straight border, something in the way, kerbs that end as if sawn off. In the outskirts: a door without its wall, pallets in the air, a fence
    # across the road, and a town without green around it.
    foreach(damage sunk bare straight blocked kerb off_wall in_air across open)
        add_test(NAME world_check_catches_${damage} COMMAND check_world ${world}/world.txt --catch ${damage})
        list(APPEND world_checks world_check_catches_${damage})
    endforeach()
    # Six people by chance between yards and allotments.
    add_test(NAME world_on_foot COMMAND check_walk ${world}/world.txt minutes=24 seed=5 area=-60,2,104,108 from=38.5,1.7,44 from=20,1.8,41 from=54,1.8,30 from=90,2,30 from=30,2,70 from=43,2,60)
    set_tests_properties(world_edge world_on_foot ${world_checks} PROPERTIES FIXTURES_REQUIRED "world;world_land" WORKING_DIRECTORY ${TEST_OUT}/runs/world PROCESSORS 2 TIMEOUT 120)
endif()

add_executable(check_showcase check_showcase.cpp scene_checks.cpp mesh_builder.cpp ray_scene.cpp)
target_link_libraries(check_showcase PRIVATE vkplay_base)
set(showcase ${CMAKE_SOURCE_DIR}/assets/models/showcase)
file(MAKE_DIRECTORY ${TEST_OUT}/runs/showcase)
add_test(NAME showcase_scene COMMAND check_showcase ${showcase}/showcase.gltf ${showcase}/poses.txt WORKING_DIRECTORY ${TEST_OUT}/runs/showcase)
set_tests_properties(showcase_scene PROPERTIES TIMEOUT 300)
# The leaves that fall in it, and leaves that would fall through walls.
add_test(NAME showcase_leaves COMMAND check_showcase ${showcase}/showcase_leaves.gltf --leaves WORKING_DIRECTORY ${TEST_OUT}/runs/showcase)
add_test(NAME showcase_leaves_catches_aside COMMAND check_showcase ${showcase}/showcase_leaves.gltf --leaves --catch aside WORKING_DIRECTORY ${TEST_OUT}/runs/showcase)
set_tests_properties(showcase_leaves showcase_leaves_catches_aside PROPERTIES TIMEOUT 300)
# The check itself, on a scene damaged on purpose. In release builds only:
# unoptimised, each run takes about a minute.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(damage leak crack inside_out coplanar texture linen mosaic polished rows sunk lids)
        add_test(NAME showcase_check_catches_${damage}
            COMMAND check_showcase ${showcase}/showcase.gltf ${showcase}/poses.txt --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/showcase)
    endforeach()
endif()

add_executable(check_night_alley check_night_alley.cpp scene_checks.cpp mesh_builder.cpp ray_scene.cpp)
target_link_libraries(check_night_alley PRIVATE vkplay_base)
set(alley ${CMAKE_SOURCE_DIR}/assets/models/night_alley)
file(MAKE_DIRECTORY ${TEST_OUT}/runs/night_alley)
add_test(NAME night_alley_scene COMMAND check_night_alley ${alley}/night_alley.gltf ${alley}/poses.txt WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
add_test(NAME night_alley_walks COMMAND check_night_alley ${alley}/night_alley_walker.gltf walks WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
add_test(NAME night_alley_moves COMMAND check_night_alley ${alley}/night_alley_moving.gltf moves WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
set_tests_properties(night_alley_scene night_alley_moves night_alley_walks PROPERTIES TIMEOUT 300)
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(damage leak inside_out coplanar texture lamp water crowd lids blank)
        add_test(NAME night_alley_check_catches_${damage}
            COMMAND check_night_alley ${alley}/night_alley.gltf ${alley}/poses.txt --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
    endforeach()
    foreach(damage knees slide detour early ghost)
        add_test(NAME night_alley_walks_catches_${damage}
            COMMAND check_night_alley ${alley}/night_alley_walker.gltf walks --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
    endforeach()
    foreach(damage lamp_wanders lamp_grows jump hurry collision meeting)
        add_test(NAME night_alley_moves_catches_${damage}
            COMMAND check_night_alley ${alley}/night_alley_moving.gltf moves --catch ${damage} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
    endforeach()
endif()

# The person made by others (scripts/fetch-person.cmake). Reported as skipped where nobody has fetched him.
set(person ${CMAKE_SOURCE_DIR}/assets/downloaded/rocketbox)
set(person_lane ${CMAKE_SOURCE_DIR}/assets/downloaded/night_alley_person/night_alley_person.gltf)
foreach(mistake 0 325 326)
    set(name person_walk)
    if(mistake)
        set(name person_walk_break_${mistake})
    endif()
    add_test(NAME ${name} COMMAND make_night_alley --person ${person} ${alley} ${TEST_OUT}/runs/person_walk walk=1 mistake=${mistake})
    if(mistake)
        set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "above the ground: WRONG")
    endif()
    if(NOT EXISTS ${person}/person.fbx)
        set_tests_properties(${name} PROPERTIES DISABLED ON)
    endif()
endforeach()
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    foreach(damage none knees slide detour early)
        set(name night_alley_person_walks_catches_${damage})
        set(more --catch ${damage})
        if(damage STREQUAL none)
            set(name night_alley_person_walks)
            set(more "")
        endif()
        add_test(NAME ${name} COMMAND check_night_alley ${person_lane} walks ${more} WORKING_DIRECTORY ${TEST_OUT}/runs/night_alley)
        set_tests_properties(${name} PROPERTIES TIMEOUT 300)
        if(NOT EXISTS ${person_lane})
            set_tests_properties(${name} PROPERTIES DISABLED ON)
        endif()
    endforeach()
endif()

# assets/models/motion_scene.*, moving_scene.*, moving_lamps.*
add_executable(make_motion_scene make_motion_scene.cpp)
target_link_libraries(make_motion_scene PRIVATE vkplay_base stb)

# assets/models/reference/*
add_executable(make_reference_scenes make_reference_scenes.cpp)
target_link_libraries(make_reference_scenes PRIVATE vkplay_warnings glm::glm stb)

# Fights between pilots of our own (src/game), hundreds of them, without a picture.
add_executable(check_fight check_fight.cpp)
target_link_libraries(check_fight PRIVATE vkplay_game)
target_compile_definitions(check_fight PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
# The same with a made-up hand on a mouse in the player's seat: how much does it hit?
add_executable(check_hand check_hand.cpp)
target_link_libraries(check_hand PRIVATE vkplay_scenes)
target_compile_definitions(check_hand PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    # Three waves in the fighter that is no longer the ship one begins with: 78 of 100 since raiders share a purse. 300 fights stray from that by 3 on their own, so here is room for more; measure more of them before the numbers are changed.
    add_test(NAME fight_by_chance COMMAND check_fight fights=100 seeds=3 won=65,90)
    add_test(NAME fight_is_cheap COMMAND check_fight ships=40 seconds=60)
    # What somebody who flies well has before him in the first ship, alone: the easy ones are won, and none goes on for ever.
    add_test(NAME fight_practice_easy COMMAND check_fight practice=0 fights=40 skill=0.8 won=90,100)
    add_test(NAME fight_practice_three COMMAND check_fight practice=1 fights=40 skill=0.8 won=80,100)
    add_test(NAME fight_practice_lancer COMMAND check_fight practice=2 fights=40 skill=0.8 won=85,100)
    add_test(NAME fight_practice_gnats COMMAND check_fight practice=3 fights=40 skill=0.8 won=85,100)
    add_test(NAME fight_practice_bulwark COMMAND check_fight practice=4 fights=40 skill=0.8 won=8,60)
    add_test(NAME fight_practice_in_a_gnat COMMAND check_fight practice=11 fights=40 skill=0.8 won=70,100)
    add_test(NAME fight_can_be_aimed COMMAND check_hand fights=60 at_least=37)      # 23 without any help; 38 to 43 with other seeds
    # Every ship with each ready-made fitting and the extremes, in all six fights: none is the best in all of them, and none is a mistake.
    foreach(ship 0 1 2 3 4 5)
        add_test(NAME fight_fittings_${ship} COMMAND check_fight outfits=40 skill=0.8 flies=${ship})
        set_tests_properties(fight_fittings_${ship} PROPERTIES PROCESSORS 4 TIMEOUT 600)
    endforeach()
    set_tests_properties(fight_can_be_aimed PROPERTIES PROCESSORS 2 TIMEOUT 300)
    set_tests_properties(fight_by_chance PROPERTIES PROCESSORS 4 TIMEOUT 600)
else()
    add_test(NAME fight_by_chance COMMAND check_fight fights=6)      # nobody asks for a share of so few
    set_tests_properties(fight_by_chance PROPERTIES PROCESSORS 4 TIMEOUT 900)
endif()

# The station that is seen and the one that the rules know have the same numbers in two files.
add_executable(check_station check_station.cpp ray_scene.cpp)
target_link_libraries(check_station PRIVATE vkplay_base vkplay_game)
add_test(NAME station_is_what_is_felt COMMAND check_station ${CMAKE_SOURCE_DIR}/assets/models/space/station/station.gltf rays=60000)
add_test(NAME station_break_moved COMMAND check_station ${CMAKE_SOURCE_DIR}/assets/models/space/station/station.gltf rays=60000 catch=moved)
# The same for the mine, whose shape has been measured by tools/space/hulls.py.
set(mine ${CMAKE_SOURCE_DIR}/assets/models/space/mine.gltf rays=60000 hull=${CMAKE_SOURCE_DIR}/assets/game/places/mine.hull)
add_test(NAME mine_is_what_is_felt COMMAND check_station ${mine})
add_test(NAME mine_break_moved COMMAND check_station ${mine} catch=moved)
# And for the shipyard: mostly girders, which are thicker for the rules than for the eye.
set(yard ${CMAKE_SOURCE_DIR}/assets/models/space/shipyard.gltf rays=30000 open=1 hull=${CMAKE_SOURCE_DIR}/assets/game/places/shipyard.hull)
add_test(NAME space_yard_is_what_is_felt COMMAND check_station ${yard})
add_test(NAME space_yard_break_moved COMMAND check_station ${yard} catch=moved)
set(nest ${CMAKE_SOURCE_DIR}/assets/models/space/nest.gltf rays=30000 open=1 only=nest hull=${CMAKE_SOURCE_DIR}/assets/game/places/nest.hull)
add_test(NAME space_nest_is_what_is_felt COMMAND check_station ${nest})
add_test(NAME space_nest_break_moved COMMAND check_station ${nest} catch=moved)
set_tests_properties(station_break_moved mine_break_moved space_yard_break_moved space_nest_break_moved PROPERTIES WILL_FAIL ON)
