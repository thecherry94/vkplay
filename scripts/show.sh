#!/usr/bin/env bash
# Opens one of our own scenes in a window: the same as show.ps1, with the same
# words and settings (the test show_scripts_agree compares them). Runs inside
# the container; from outside: scripts/dev.sh show [dry|dusk|flight|still|court|court-dusk|town|town-day|land|lake|world|space]
# One walks there (W A S D, Shift runs, Space jumps, C kneels); F switches to flying, L is a torch.
set -eu
cd "$(dirname "$0")/.."

scene=lane
case "${1:-}" in lane | dry | dusk | flight | still | court | court-dusk | town | town-day | land | lake | world | space) scene=$1; shift ;; esac

# A fight in space. All its settings are its own (src/scenes/space/space_scene.cpp).
[ "$scene" = space ] && exec build/linux-release/vkplay --scene space --size 1920x1080 "$@"

# The person of the lane is made on this computer, out of the lane's files. Once those have changed he no longer fits them, and his
# file cannot be loaded. The scene starts without him then.
#   fits <his file> <what it was made of>...
fits() {
    local person=$1 part again=
    [ -f "$person" ] || return 1
    for part in "${@:2}"; do
        [ "$part" -nt "$person" ] || continue
        [ -f assets/downloaded/people/people.gltf ] && again=", then scripts/dev.sh people"
        echo "show.sh: the lane or its town has changed since the person in it was made, so he stays away. To make him anew: scripts/dev.sh person$again" >&2
        return 1
    done
}

# One path per pixel, cleaned up and enlarged by Ray Reconstruction from 960x540 pixels, whatever the screen: a quarter of 1920x1080, a seventh of
# 2560x1440. In blind tests nobody could tell either from more. Without DLSS the program takes our own denoiser and says so.
# Areas come closer to each other by 0.4 at the most, by night by 0.5: the usual curve takes the more colour out of a lamp the brighter it is shown.
options=(--set renderer=2 --set upscaler=3 --set render_lines=540 --set shine_spread=1 --set local_tone=0.4 --size 1920x1080 --on-foot)
if [ "$scene" = court ] || [ "$scene" = court-dusk ]; then
    options+=(--model assets/models/showcase/showcase_leaves.gltf --camera 4.2,1.65,3.75,50,-3 --set bloom=0.05 --set particles=1)
    # At dusk the fire is the light of the court. The hour stands still.
    if [ "$scene" = court-dusk ]; then
        options+=(--set time_of_day=18.6 --set day_speed=0 --set clouds=0.35
            --set exposure=1.3 --set auto_exposure=1 --set exposure_strength=0.5 --set local_tone=0.2)
    else
        options+=(--set sun_azimuth=62 --set sun_elevation=60 --set sun_size=0.53 --set exposure=2.25)
    fi
elif [ "$scene" = land ]; then
    # An afternoon in June. This scene is not in Git: it is made here, at first and whenever its program has changed.
    folder=assets/made/land
    build/linux-release/make_land fresh "$folder"
    options+=(--model "$folder/land.gltf" --flight "$folder/walk.txt" --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0
        --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set wind=1 --set exposure=1 --set auto_exposure=1
        --set steam=1 --set people=1)     # smoke from two chimneys, and two cats
elif [ "$scene" = lake ]; then
    # The same land with a lake in its valley: a walk along the shore. Made here as well.
    folder=assets/made/lake
    build/linux-release/make_land lake "$folder"
    options+=(--model "$folder/land.gltf" --flight "$folder/walk.txt" --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0
        --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set wind=1 --set exposure=1 --set auto_exposure=1
        --set steam=1 --set people=1)
elif [ "$scene" = world ]; then
    # Three quarters of the town in the open land, each a file of its own: at the end of a street one looks out, and walks into the meadow. Made here as well.
    folder=assets/made/world
    build/linux-release/make_land world "$folder"
    lane=assets/models/night_alley/night_alley_walker.gltf
    person=assets/downloaded/night_alley_person/night_alley_person.gltf
    world=$folder/world.txt
    fits "$person" assets/models/night_alley/night_alley.gltf assets/models/night_alley/night_alley.bin && lane=$person && world=$folder/world_person.txt
    build/linux-release/make_town --world "$lane" assets/models/town "$folder" 1
    for number in 2 3; do build/linux-release/make_town --world assets/models/night_alley/night_alley.gltf assets/models/town "$folder" "$number"; done
    options+=(--model "$world" --flight "$folder/walk.txt" --set time_of_day=15.5 --set day_of_year=170 --set day_speed=0
        --set clouds=0.3 --set haze=0.2 --set cloud_shadows=1 --set wind=1 --set exposure=1 --set auto_exposure=1
        --set bloom=0.05 --set steam=1 --set particles=1 --set people=1 --set make_way=1)
elif [ "$scene" = town ] || [ "$scene" = town-day ]; then
    folder=assets/models/town
    model=$folder/town.gltf
    person=assets/downloaded/town_person/town_person.gltf
    fits "$person" assets/models/night_alley/night_alley.gltf assets/models/night_alley/night_alley.bin $folder/town.gltf $folder/town.bin $folder/people.txt $folder/free_ground.png && model=$person
    [ -f assets/downloaded/people/people.gltf ] || echo "Nobody is in the streets yet but two cats. To get the people, once: scripts/dev.sh people"
    options+=(--model "$model" --set bloom=0.05 --set auto_exposure=1 --set steam=1 --set particles=1 --set wind=1 --set people=1 --set make_way=1)
    # By day it has just rained, and one walks along the long street.
    if [ "$scene" = town-day ]; then
        options+=(--flight "$folder/walk.txt" --set time_of_day=14 --set day_speed=0 --set clouds=0.4 --set exposure=1.3)
    else
        options+=(--environment "$folder/town_sky.hdr" --flight "$folder/flight.txt"
            --set sun_strength=0 --set exposure=1 --set exposure_strength=0.3 --set fog=0.04 --set fog_height=6 --set rain=1 --set local_tone=0.5)
    fi
else
    # At dusk there is a real sky with clouds, and a day takes twelve minutes: first the sun sets.
    folder=assets/models/night_alley
    model=$folder/night_alley_walker.gltf
    # A real person walks there once scripts/fetch-person.cmake has fetched him.
    person=assets/downloaded/night_alley_person/night_alley_person.gltf
    if [ "$scene" = still ]; then model=$folder/night_alley.gltf
    elif fits "$person" $folder/night_alley.gltf $folder/night_alley.bin; then model=$person; fi
    options+=(--model "$model" --set bloom=0.05 --set fog_height=6 --set steam=1
        --set particles=1 --set wind=1)
    if [ "$scene" = dusk ]; then
        options+=(--set time_of_day=17.5 --set day_speed=120 --set north=100 --set clouds=0.35 --set stars=1
            --set city_azimuth=180 --set exposure=0.8 --set auto_exposure=1 --set exposure_strength=0.5 --set fog=0.01)
    else
        # An eye that gets used to the dark, but only by a third of the way: night stays night.
        options+=(--environment "$folder/night_sky.hdr" --set sun_strength=0 --set exposure=1 --set auto_exposure=1 --set exposure_strength=0.3 --set fog=0.04 --set local_tone=0.5)
    fi
    case "$scene" in lane | flight) options+=(--set rain=1) ;; esac
    case "$scene" in
        # The clock starts at second 3: before that, the man in the raincoat fills the picture with his back.
        lane | dry | dusk) options+=(--camera 0.1,1.15,4.9,0,-4 --set time=3 --set time=-1@1) ;;
        *) options+=(--flight "$folder/flight.txt") ;;
    esac
fi
exec build/linux-release/vkplay "${options[@]}" "$@"
