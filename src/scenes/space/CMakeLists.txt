# The fight in space: the rules are src/game, the renderer is the scene "model" through its stage.h.
target_sources(vkplay_scenes PRIVATE space_scene.cpp ambush_shown.cpp arrivals.cpp arrivals_shown.cpp bow_shown.cpp cockpit.cpp desk_facts.cpp fight_shown.cpp hud.cpp hud_cockpit.cpp hud_screens.cpp hud_station.cpp hud_workshop.cpp look.cpp pen.cpp pen_kit.cpp lane_shown.cpp mine_shown.cpp mounts.cpp nest_shown.cpp night_shown.cpp place_loader.cpp ship_outline.cpp signs_shown.cpp shield_spot.cpp splinters_shown.cpp steering.cpp traffic_shown.cpp workshop_shown.cpp wrecks_shown.cpp yard_shown.cpp hud_marks.cpp hud_parts.cpp holo_shown.cpp holo_squares.cpp)
target_link_libraries(vkplay_scenes PUBLIC vkplay_game)
vkplay_compile_shaders(space_shaders hologram.slang hologram_lines.slang)
add_dependencies(vkplay_scenes space_shaders)

add_executable(test_space test_space.cpp)
target_link_libraries(test_space PRIVATE vkplay_scenes)
target_compile_definitions(test_space PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
add_test(NAME space_steering_and_marks COMMAND test_space)
# The displays as pictures, without a card: hud_preview <screen> <look> <out.png>.
add_library(hud_samples OBJECT hud_samples.cpp hud_samples_station.cpp hud_samples_hall.cpp)
target_link_libraries(hud_samples PUBLIC vkplay_scenes)
target_compile_definitions(hud_samples PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
add_executable(hud_preview hud_preview.cpp)
target_link_libraries(hud_preview PRIVATE hud_samples vkplay_scenes)
add_executable(test_hud_station test_hud_station.cpp)
target_link_libraries(test_hud_station PRIVATE hud_samples vkplay_scenes)
add_test(NAME hud_station COMMAND test_hud_station)
add_test(NAME hud_station_notices COMMAND test_hud_station break)
# The screens of the workshop: words can be read, and clicks find what they are on.
add_executable(test_hud_workshop test_hud_workshop.cpp)
target_link_libraries(test_hud_workshop PRIVATE hud_samples vkplay_scenes)
add_test(NAME hud_workshop COMMAND test_hud_workshop)
# No words over words, none outside of the picture, none before the sight, none too small: in flight, in every look.
add_executable(test_hud_flight test_hud_flight.cpp)
target_link_libraries(test_hud_flight PRIVATE hud_samples vkplay_scenes)
add_test(NAME hud_flight COMMAND test_hud_flight)
add_executable(test_places test_places.cpp)
target_link_libraries(test_places PRIVATE vkplay_scenes)
target_compile_definitions(test_places PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
add_test(NAME space_places COMMAND test_places)
add_executable(test_shown test_shown.cpp)
target_link_libraries(test_shown PRIVATE vkplay_scenes)
target_compile_definitions(test_shown PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
add_test(NAME space_shown COMMAND test_shown)
add_executable(test_holo test_holo.cpp)
target_link_libraries(test_holo PRIVATE vkplay_scenes)
target_compile_definitions(test_holo PRIVATE VKPLAY_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")
add_test(NAME space_holo COMMAND test_holo)

# The fight itself, without a window: a pilot flies the player's ship. A second round begins while the first one runs, then a look from the nose; nothing may be left over or refused.
vkplay_run_test(space_gpu_rounds CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set arena=1 --set bot=1 --size 640x360 --set upscaler=1 --frames 110 --set again=1@40 --set first_person=1@70 --set bursts=0.5
    --screenshot ${TEST_OUT}/space_rounds.png)
# The mine and what goes on there.
vkplay_run_test(space_gpu_mine CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set begin_at=1 --size 640x360 --set upscaler=1 --frames 60 --screenshot ${TEST_OUT}/space_mine.png)
# The shipyard, seen from inside of what is built there.
vkplay_run_test(space_gpu_yard CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=9 --size 640x360 --set upscaler=1 --frames 60 --screenshot ${TEST_OUT}/space_yard.png)
# In the raiders' hall, among their lamps.
vkplay_run_test(space_gpu_nest CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=14 --size 640x360 --set upscaler=1 --frames 60 --screenshot ${TEST_OUT}/space_nest.png)
vkplay_run_test(space_gpu_nest_dark CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=14 --set reactor=0@10 --set dish=0@20 --size 640x360 --set upscaler=1 --frames 130 --screenshot ${TEST_OUT}/space_nest_dark.png)
# Through its caves, in by the throat and out to the sun.
vkplay_run_test(space_gpu_caves CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set begin_at=3 --set ambush=0 --set approach=5 --size 640x360 --set upscaler=1 --frames 2600 --screenshot ${TEST_OUT}/space_caves.png)
# Raiders pull somebody out of fast flight who does nothing against it: the whole of it, from the start to the shots.
vkplay_run_test(space_gpu_ambush CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=1 --set seed=2 --set approach=2 --size 640x360 --set upscaler=1 --frames 1900 --screenshot ${TEST_OUT}/space_ambush.png)
# To a wreck beside the way.
vkplay_run_test(space_gpu_signal CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set signs=1 --set approach=3 --size 640x360 --set upscaler=1 --frames 3700 --screenshot ${TEST_OUT}/space_signal.png)
# Through the lane.
vkplay_run_test(space_gpu_lane CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=3 --set approach=4 --size 640x360 --set upscaler=1 --frames 2700 --screenshot ${TEST_OUT}/space_lane.png)
# Around Kestrel: the smaller stations and everybody who is under way there; along the highway; and raiders who fall upon a freighter.
vkplay_run_test(space_gpu_traffic CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=24 --size 640x360 --set upscaler=1 --frames 60 --screenshot ${TEST_OUT}/space_traffic.png)
vkplay_run_test(space_gpu_highway CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set visit=28 --size 640x360 --set upscaler=1 --frames 1500 --screenshot ${TEST_OUT}/space_highway.png)
vkplay_run_test(space_gpu_raid CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=29 --set raid=1 --set seed=4 --size 640x360 --set upscaler=1 --frames 3000 --screenshot ${TEST_OUT}/space_raid.png)
# Somebody is hailed, and then the Watch comes.
vkplay_run_test(space_gpu_contact CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=31 --set seed=2 --set contact=1 --set standing=-80@150 --size 640x360 --set upscaler=1 --frames 1100 --screenshot ${TEST_OUT}/space_contact.png)
# The weapons come out, and go in again, beside a station that says something about it.
vkplay_run_test(space_gpu_weapons CODE 0 REGEX "weapons in" WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set visit=35 --set seed=2 --set weapons=1@20 --set weapons=0@120 --size 640x360 --set upscaler=1 --frames 200 --screenshot ${TEST_OUT}/space_weapons.png)
# The weapons that a workshop sells, at a corvette that stands there: a lance and seekers, then a rail gun and torpedoes, then pulses, a scatter gun and a swarm.
vkplay_run_test(space_gpu_arms CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=2 --set capital=2 --set weapons=1 --set arms=200 --set trigger=1 --set arms=22@150 --set trigger=2@150 --set arms=111@300 --set trigger=1@340
    --size 640x360 --set upscaler=1 --frames 420 --screenshot ${TEST_OUT}/space_arms.png)
# In the cockpit: weapons come out, something breaks, and he looks at every side of it. Then from outside again.
vkplay_run_test(space_gpu_cockpit CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=4 --set first_person=1 --set weapons=1@10 --set trigger=1@20 --set hurts=1@30 --set look=60@40 --set look=-150@55 --set look_up=-50@60 --set look=0@70 --set look_up=0@70 --set burst=2@75 --set burst=0@80 --set burst=1@92 --set power=1@95 --set power=0@97 --set power=3@98 --set first_person=0@100 --size 640x360 --set upscaler=1 --frames 120 --screenshot ${TEST_OUT}/space_cockpit.png)
# From the seats that ships have of their own: shots, a look all around, from outside and in again; then another ship. No shader may be made while somebody waits for the first picture.
foreach(ship shrike gyrfalcon buzzard harrier gnat)
    vkplay_run_test(space_gpu_seat_${ship} CODE 0 WITHOUT "is refused|could not come|no mesh|made while a picture waits" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set ${ship}=1 --set first_person=1 --set weapons=1@10 --set trigger=1@120 --set look=70@130 --set look=-140@140 --set look_up=-50@145 --set trigger=0@150 --set first_person=0@160 --set first_person=1@170 --size 640x360 --set upscaler=1 --frames 200 --screenshot ${TEST_OUT}/space_seat_${ship}.png)
endforeach()
# Parts of both ships are hurt or out: smoke, sparks, a dead engine, the two displays, a clock for the air.
vkplay_run_test(space_gpu_parts CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set visit=4 --set hurts=1@20 --size 640x360 --set upscaler=1 --frames 120 --screenshot ${TEST_OUT}/space_parts.png)
# Through the curtain into Kestrel's hall, and down on the pad.
vkplay_run_test(space_gpu_dock CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set visit=38 --set seed=2 --set dock=2 --size 640x360 --set upscaler=1 --frames 1100 --screenshot ${TEST_OUT}/space_dock.png)
# In a berth: the pages of a station.
vkplay_run_test(space_gpu_desk CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set visit=38 --set seed=2 --set dock=2 --set page=1 --size 640x360 --set upscaler=1 --frames 1300 --screenshot ${TEST_OUT}/space_desk.png)
# Down into the workshop: a lance, a scatter gun and torpedoes are put in and out, a look at another part, and up again.
vkplay_run_test(space_gpu_workshop CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set visit=38 --set seed=2 --set dock=2 --set shop=3 --set shop=12@1520 --set shop=23@1700 --set shop=50@1880 --set shop=100@1940
    --size 640x360 --set upscaler=1 --frames 2150 --screenshot ${TEST_OUT}/space_workshop.png)
# A corvette of his own: in a fight with all it has, over the roof of its bridge, and taken in at the quay, from where one sees it; and the hall, from which one looks at it.
vkplay_run_test(space_gpu_petrel CODE 0 WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=2 --set visit=4 --set petrel=1 --set weapons=1 --set trigger=1 --set trigger=2@150 --set first_person=1@200 --size 640x360 --set upscaler=1 --frames 320 --screenshot ${TEST_OUT}/space_petrel.png)
vkplay_run_test(space_gpu_quay CODE 0 REGEX "in a berth at Kestrel" WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=2 --set visit=38 --set dock=2 --set petrel=1 --set page=3 --size 640x360 --set upscaler=1 --frames 2400 --screenshot ${TEST_OUT}/space_quay.png)
vkplay_run_test(space_gpu_ships CODE 0 REGEX "looks at Your ships" WITHOUT "could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=2 --set visit=38 --set dock=2 --set shop=82 --set shop=83@1480 --set shop=3@1560 --size 640x360 --set upscaler=1 --frames 1700 --screenshot ${TEST_OUT}/space_ships.png)
# Raiders that end in each of the three ways, seen from close by.
vkplay_run_test(space_gpu_ends CODE 0 WITHOUT "is refused|could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=2 --set visit=4 --set ends=2@60 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_ends.png)
vkplay_run_test(space_gpu_ends_in_parts CODE 0 WITHOUT "is refused|could not come|does not arrive" ARGS --scene space --validate --set ambush=0 --set seed=2 --set visit=4 --set ends=3@60 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_ends_in_parts.png)
# The two ships out of flat planes: weapons out, a shot, what key B does; and how they come apart.
vkplay_run_test(space_gpu_shrike CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set shrike=1 --set weapons=1 --set trigger=2@120 --set trigger=3@200 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_shrike.png)
vkplay_run_test(space_gpu_gyrfalcon CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set gyrfalcon=1 --set weapons=1 --set trigger=2@120 --set trigger=3@200 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_gyrfalcon.png)
vkplay_run_test(space_gpu_buzzard CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set buzzard=1 --set weapons=1 --set trigger=2@120 --set trigger=3@200 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_buzzard.png)
vkplay_run_test(space_gpu_harrier CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set harrier=1 --set weapons=1 --set trigger=2@120 --set trigger=3@200 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_harrier.png)
# The smallest ship, by somebody who owns one: a laser, then its gun; and the same as raiders come in it, a whole swarm against a pilot who shoots back.
vkplay_run_test(space_gpu_gnat CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set gnat=1 --set weapons=1 --set trigger=1@80 --set trigger=2@140 --size 640x360 --set upscaler=1 --frames 220 --screenshot ${TEST_OUT}/space_gnat.png)
vkplay_run_test(space_gpu_gnats CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh|no room" ARGS --scene space --validate --set save=0 --set seed=3 --set arena=1 --set raiders=2 --set bot=1 --set ends=2@500 --size 640x360 --set upscaler=1 --frames 640 --screenshot ${TEST_OUT}/space_gnats.png)
# Lancers alone, until they have shown their lamp, shot and passed: seen from beside the one who is closest. By the rules the first shot falls at frame 418.
vkplay_run_test(space_gpu_lancer CODE 0 REGEX "a Lancer shoots its lance" WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set save=0 --set seed=3 --set arena=1 --set raiders=1 --set bot=1 --set photo=16 --set photo_around=35 --set photo_theirs=1 --size 640x360 --set upscaler=1 --set ends=3@460 --frames 530 --screenshot ${TEST_OUT}/space_lancer.png)
# Holograms (holo_shown.h): his own ship and the target as they stand, a second later, and a ship whose mesh is not there. Then how long they take, and that nothing is drawn while nobody asks.
find_package(Python3 3.9 COMPONENTS Interpreter REQUIRED)
set(holo --scene space --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set hud=0 --set harrier=1 --size 1280x720 --set upscaler=1)
# A setting reaches the displays one picture later.
vkplay_run_test(space_gpu_holo CODE 0 WITHOUT "is refused|could not come|no mesh|no pictures|no holograms" ARGS ${holo} --validate --set holo=3 --set holo=1@57 --set holo=2@58 --frames 60 --record 3 --screenshot ${TEST_OUT}/space_holo.png)
add_test(NAME space_gpu_holo_lines COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/holo_lines.py ${TEST_OUT}/space_holo_0057.png ${TEST_OUT}/space_holo_0058.png ${TEST_OUT}/space_holo_0059.png)
set_tests_properties(space_gpu_holo PROPERTIES FIXTURES_SETUP space_holo TIMEOUT 300)
# Every pass waits for what it reads, those of the effects included: until 2027-01-01 nobody had asked that in space.
vkplay_run_test(space_gpu_waiting CODE 0 ARGS ${holo} --validate --validate-shaders --set holo=1 --frames 12 --screenshot ${TEST_OUT}/space_waiting.png)
set_tests_properties(space_gpu_waiting PROPERTIES TIMEOUT 300)
set_tests_properties(space_gpu_holo_lines PROPERTIES FIXTURES_REQUIRED space_holo)
foreach(who asked rests)
    set(shows 0)
    if(who STREQUAL asked)
        set(shows 1)
    endif()
    vkplay_run_test(space_gpu_holo_${who} CODE 0 ARGS ${holo} --set holo=${shows} --frames 20 --benchmark ${TEST_OUT}/space_holo_${who}.json)
    add_test(NAME space_gpu_holo_${who}_seen COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/holo_lines.py ${who} ${TEST_OUT}/space_holo_${who}.json)
    set_tests_properties(space_gpu_holo_${who} PROPERTIES FIXTURES_SETUP space_holo_${who} TIMEOUT 300)
    set_tests_properties(space_gpu_holo_${who}_seen PROPERTIES FIXTURES_REQUIRED space_holo_${who})
endforeach()
# Twenty-six fights one after the other in a ship with a run of its own: what stood there before has gone each time. Until 2027-01-01 its hull, its glass and its pilot stayed, and after four fights there was no place left for him.
# There are 22 places for glass and as many for pilots, so fewer rounds would not notice those. Runs with more places than that: space_shown, which needs one round.
set(again)
foreach(round RANGE 22)
    math(EXPR frame "20 + 8 * ${round}")            # a place rests for some frames before somebody else may have it
    list(APPEND again --set again=1@${frame})
endforeach()
vkplay_run_test(space_gpu_again CODE 0 WITHOUT "is refused|could not come|no mesh|no room" ARGS --scene space --validate --set save=0 --set ambush=0 --set seed=2 --set visit=4 --set harrier=1 ${again} --size 640x360 --set upscaler=1 --frames 210 --screenshot ${TEST_OUT}/space_again.png)
# A trial flight in the raiders' ship: its lance loads while the trigger is held, and then it shoots.
vkplay_run_test(space_gpu_lancer_flown CODE 0 REGEX "a Lancer shoots its lance" WITHOUT "is refused|could not come|no mesh|no room" ARGS --scene space --validate --set save=0 --set ambush=0 --set seed=2 --set visit=4 --set lancer=1 --set weapons=1 --set trigger=1 --size 640x360 --set upscaler=1 --frames 260 --screenshot ${TEST_OUT}/space_lancer_flown.png)
vkplay_run_test(space_gpu_ends_of_planes CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set raiders=5 --set ends=3@60 --size 640x360 --set upscaler=1 --frames 300 --screenshot ${TEST_OUT}/space_ends_of_planes.png)
# A Bulwark with two Skuas, seen from beside the raider who is closest: weapons out, shots, and all of them end in parts.
vkplay_run_test(space_gpu_bulwark CODE 0 WITHOUT "is refused|could not come|does not arrive|no mesh|no room" ARGS --scene space --validate --set save=0 --set seed=3 --set arena=1 --set raiders=3 --set bot=1 --set photo=34 --set photo_around=35 --set photo_up=16 --set photo_theirs=1 --size 640x360 --set upscaler=1 --set ends=3@460 --frames 530 --screenshot ${TEST_OUT}/space_bulwark.png)
# Behind the glass of both sits somebody: seen from close by.
find_package(Python3 3.9 COMPONENTS Interpreter REQUIRED)
foreach(ship gyrfalcon shrike buzzard harrier gnat)
    set(view --set photo=8 --set photo_around=28 --set photo_up=26 --set photo_along=-8.5 --set photo_fov=36)
    set(seen 0.44 0.15 0.60 0.42)
    if(ship STREQUAL shrike)
        set(view --set photo=10 --set photo_around=28 --set photo_up=30 --set photo_along=-5 --set photo_fov=34)
        set(seen 0.44 0.22 0.60 0.44)
    elseif(ship STREQUAL buzzard)
        set(view --set photo=11 --set photo_around=-24 --set photo_up=30 --set photo_along=-6.5 --set photo_fov=34)
        set(seen 0.76 0.08 0.90 0.30 0.002)          # amber lamps in there, and few blue ones
    elseif(ship STREQUAL harrier)
        set(view --set photo=10 --set photo_around=30 --set photo_up=24 --set photo_along=-7.6 --set photo_fov=34)
        set(seen 0.44 0.15 0.60 0.42 0.003)         # white lamps in there, and few blue ones
    elseif(ship STREQUAL gnat)
        set(view --set photo=5 --set photo_around=28 --set photo_up=34 --set photo_along=-2 --set photo_fov=34)
        set(seen 0.24 0.28 0.44 0.66 0.002)         # one bulb in there, and three small screens
    endif()
    vkplay_run_test(space_gpu_cabin_${ship} CODE 0 WITHOUT "is refused|could not come|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set apart=8 --set hud=0 --set ${ship}=1 ${view} --size 640x360 --set upscaler=1 --set scale=1 --frames 90 --screenshot ${TEST_OUT}/space_cabin_${ship}.png)
    add_test(NAME space_gpu_cabin_${ship}_seen COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/looks_in.py ${TEST_OUT}/space_cabin_${ship}.png ${seen})
    set_tests_properties(space_gpu_cabin_${ship} PROPERTIES FIXTURES_SETUP space_cabin_${ship} TIMEOUT 240)
    set_tests_properties(space_gpu_cabin_${ship}_seen PROPERTIES FIXTURES_REQUIRED space_cabin_${ship})
endforeach()
# And two in a Bulwark, which nobody of ours flies: it stands there (24 in ShipKind).
vkplay_run_test(space_gpu_cabin_bulwark CODE 0 WITHOUT "is refused|could not come|no mesh" ARGS --scene space --validate --set ambush=0 --set save=0 --set seed=2 --set visit=4 --set poses=24 --set hud=0 --set photo=17 --set photo_around=20 --set photo_up=40 --set photo_along=-3.1 --set photo_fov=34 --size 640x360 --set upscaler=1 --set scale=1 --frames 90 --screenshot ${TEST_OUT}/space_cabin_bulwark.png)
add_test(NAME space_gpu_cabin_bulwark_seen COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/looks_in.py ${TEST_OUT}/space_cabin_bulwark.png 0.655 0.42 0.71 0.62 0.002)
set_tests_properties(space_gpu_cabin_bulwark PROPERTIES FIXTURES_SETUP space_cabin_bulwark TIMEOUT 240)
set_tests_properties(space_gpu_cabin_bulwark_seen PROPERTIES FIXTURES_REQUIRED space_cabin_bulwark)
# The first night: the black ship tears its way in and turns; then its beam burns through a corvette. Every lamp of it has to be one: on 2026-12-30 the largest was refused, and only the log said so.
vkplay_run_test(space_gpu_night_tear CODE 0 WITHOUT "is refused|could not come|does not arrive" ARGS --scene space --validate --set seed=2 --set save=0 --set night=3 --size 640x360 --set upscaler=1 --frames 700 --screenshot ${TEST_OUT}/space_night_tear.png)
vkplay_run_test(space_gpu_night_beam CODE 0 WITHOUT "is refused|could not come|does not arrive" ARGS --scene space --validate --set seed=2 --set save=0 --set night=4 --size 640x360 --set upscaler=1 --frames 860 --screenshot ${TEST_OUT}/space_night_beam.png)
# A pilot who is taken in at Kestrel, and goes on there in another run.
set(space_saves ${CMAKE_SOURCE_DIR}/saves)
add_test(NAME space_gpu_save_none COMMAND ${CMAKE_COMMAND} -E rm -f ${space_saves}/test.txt ${space_saves}/test.txt.before)
vkplay_run_test(space_gpu_save_first CODE 0 REGEX "a new pilot" ARGS --scene space --set save=2 --set ambush=0 --set seed=2 --set dock=2 --size 640x360 --set upscaler=1 --frames 3600 --screenshot ${TEST_OUT}/space_save_first.png)
vkplay_run_test(space_gpu_save_again CODE 0 REGEX "in a berth at Kestrel" ARGS --scene space --set save=2 --set ambush=0 --set seed=7 --size 640x360 --set upscaler=1 --frames 60 --screenshot ${TEST_OUT}/space_save_again.png)
set_tests_properties(space_gpu_save_none PROPERTIES FIXTURES_SETUP space_no_pilot)
set_tests_properties(space_gpu_save_first PROPERTIES FIXTURES_REQUIRED space_no_pilot FIXTURES_SETUP space_pilot TIMEOUT 300)
set_tests_properties(space_gpu_save_again PROPERTIES FIXTURES_REQUIRED space_pilot TIMEOUT 300)
# Twice the same fight is the same picture: nothing depends on how long a frame took.
foreach(name one two)
    vkplay_run_test(space_gpu_${name} CODE 0 ARGS --scene space --set arena=1 --set bot=1 --size 640x360 --set upscaler=1 --frames 400 --screenshot ${TEST_OUT}/space_${name}.png)
endforeach()
add_test(NAME space_gpu_same COMMAND ${CMAKE_COMMAND} -E compare_files ${TEST_OUT}/space_one.png ${TEST_OUT}/space_two.png)
set_tests_properties(space_gpu_one space_gpu_two PROPERTIES FIXTURES_SETUP space_twice)
set_tests_properties(space_gpu_same PROPERTIES FIXTURES_REQUIRED space_twice)
set_tests_properties(space_gpu_seat_gnat space_gpu_gnat space_gpu_gnats space_gpu_seat_shrike space_gpu_seat_gyrfalcon space_gpu_seat_buzzard space_gpu_seat_harrier space_gpu_buzzard space_gpu_harrier space_gpu_lancer space_gpu_bulwark space_gpu_again space_gpu_lancer_flown space_gpu_shrike space_gpu_gyrfalcon space_gpu_ends_of_planes space_gpu_rounds space_gpu_mine space_gpu_yard space_gpu_nest space_gpu_nest_dark space_gpu_caves space_gpu_ambush space_gpu_signal space_gpu_lane space_gpu_traffic space_gpu_highway space_gpu_raid space_gpu_contact space_gpu_weapons space_gpu_parts space_gpu_dock space_gpu_desk space_gpu_workshop space_gpu_petrel space_gpu_quay space_gpu_ships space_gpu_night_tear space_gpu_night_beam space_gpu_ends space_gpu_ends_in_parts space_gpu_one space_gpu_two PROPERTIES TIMEOUT 300)
