# Opens one of our own scenes in a window, path-traced in real time.
#   scripts/show.ps1                 the lane on a rainy night: wind, steam, and somebody who walks
#                                    through it, from a fixed place; walk about yourself
#   scripts/show.ps1 dry             the same without rain (or move the slider "rain" in the panel)
#   scripts/show.ps1 dusk            the sun sets behind clouds and the lamps take over; a day takes twelve minutes
#   scripts/show.ps1 flight          the camera walks through the rainy lane by itself
#   scripts/show.ps1 still           the lane without wind and without anybody
#   scripts/show.ps1 court           the dyer's court by day, with a fire and falling leaves
#   scripts/show.ps1 court-dusk      the same after sunset: the fire is its light
#   scripts/show.ps1 town            the quarter around the lane, in the rain: the camera goes from the lane over
#                                    the square, down the long street and back over the roofs
#   scripts/show.ps1 town-day        the same on an afternoon after rain: a walk along the long street
#   scripts/show.ps1 land            a walk through a meadow in the wind, with woods, hills and a hamlet; made at the
#                                    first start, which takes half a minute more
#   scripts/show.ps1 lake            a walk along the shore of a lake in the valley of that land; made at the first start as well
#   scripts/show.ps1 world           three quarters of the town in that land: out of a street into the meadow. Needs 3 GB
#                                    on the graphics card, and a minute more at the first start
#   scripts/show.ps1 space           a fight in space: the mouse turns the ship and aims, the first picture tells the keys
# Hold the right mouse button to look, W A S D to walk, Shift to run, Space to
# jump, C to kneel: that ends a flight, F2 starts it again. F switches between
# walking and flying. Esc closes. Further words go to vkplay as they are, for
# example: scripts/show.ps1 lane --set upscaler=2
param([ValidateSet("lane", "dry", "dusk", "flight", "still", "court", "court-dusk", "town", "town-day", "land", "lake", "world", "space")][string]$Scene = "lane", [Parameter(ValueFromRemainingArguments)][string[]]$More)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$program = Join-Path $root "build/release/vkplay.exe"
if (-not (Test-Path $program)) { throw "Build it first: scripts/build.ps1 -Preset release" }
if (Test-Path (Join-Path $root "build/release/unfinished")) {
    throw "The last build failed or is not finished, so shaders and program may not belong together. Build again: scripts/build.ps1 -Preset release"
}

# A fight in space. All its settings are its own (src/scenes/space/space_scene.cpp).
if ($Scene -eq "space") {
    & $program --scene space --size 1920x1080 @More
    exit $LASTEXITCODE
}

# The person of the lane is made on this computer, out of the lane's files. Once those have changed he no longer fits them, and his
# file cannot be loaded. The scene starts without him then.
function Fits([string]$Person, [string[]]$MadeOf) {
    if (-not (Test-Path $Person)) { return $false }
    $made = (Get-Item $Person).LastWriteTimeUtc
    foreach ($part in $MadeOf) {
        if ((Get-Item (Join-Path $root $part)).LastWriteTimeUtc -le $made) { continue }
        $again = if (Test-Path (Join-Path $root "assets/downloaded/people/people.gltf")) { ", then cmake -P scripts/fetch-people.cmake" } else { "" }
        Write-Host "show.ps1: the lane or its town has changed since the person in it was made, so he stays away. To make him anew: cmake -P scripts/fetch-person.cmake$again"
        return $false
    }
    return $true
}

# One path per pixel, cleaned up and enlarged by Ray Reconstruction from 960x540 pixels, whatever the screen: a quarter of 1920x1080, a seventh of
# 2560x1440. In blind tests nobody could tell either from more. Without DLSS the program takes our own denoiser and says so.
# Areas come closer to each other by 0.4 at the most, by night by 0.5: the usual curve takes the more colour out of a lamp the brighter it is shown.
$options = @("--set", "renderer=2", "--set", "upscaler=3", "--set", "render_lines=540", "--set", "shine_spread=1", "--set", "local_tone=0.4", "--size", "1920x1080", "--on-foot")
if ($Scene -eq "land") {
    # An afternoon in June. This scene is not in Git: it is made here, at first and whenever its program has changed.
    $folder = Join-Path $root "assets/made/land"
    & (Join-Path $root "build/release/make_land.exe") fresh $folder
    if ($LASTEXITCODE -ne 0) { throw "The land could not be made" }
    $options += @("--model", "$folder/land.gltf", "--flight", "$folder/walk.txt", "--set", "time_of_day=15.5", "--set", "day_of_year=170", "--set", "day_speed=0",
                  "--set", "clouds=0.3", "--set", "haze=0.2", "--set", "cloud_shadows=1", "--set", "wind=1", "--set", "exposure=1", "--set", "auto_exposure=1",
                  "--set", "steam=1", "--set", "people=1")     # smoke from two chimneys, and two cats
} elseif ($Scene -eq "lake") {
    # The same land with a lake in its valley: a walk along the shore. Made here as well.
    $folder = Join-Path $root "assets/made/lake"
    & (Join-Path $root "build/release/make_land.exe") lake $folder
    if ($LASTEXITCODE -ne 0) { throw "The land with the lake could not be made" }
    $options += @("--model", "$folder/land.gltf", "--flight", "$folder/walk.txt", "--set", "time_of_day=15.5", "--set", "day_of_year=170", "--set", "day_speed=0",
                  "--set", "clouds=0.3", "--set", "haze=0.2", "--set", "cloud_shadows=1", "--set", "wind=1", "--set", "exposure=1", "--set", "auto_exposure=1",
                  "--set", "steam=1", "--set", "people=1")
} elseif ($Scene -eq "world") {
    # Three quarters of the town in the open land, each a file of its own: at the end of a street one looks out, and walks into the meadow. Made here as well.
    $folder = Join-Path $root "assets/made/world"
    $tools = Join-Path $root "build/release"
    & "$tools/make_land.exe" world $folder
    if ($LASTEXITCODE) { throw "the land for the world could not be made" }
    $lane = Join-Path $root "assets/models/night_alley/night_alley_walker.gltf"
    $person = Join-Path $root "assets/downloaded/night_alley_person/night_alley_person.gltf"
    $world = "$folder/world.txt"
    if (Fits $person "assets/models/night_alley/night_alley.gltf", "assets/models/night_alley/night_alley.bin") { $lane = $person; $world = "$folder/world_person.txt" }
    $town = Join-Path $root "assets/models/town"
    foreach ($number in 1, 2, 3) {
        if ($number -gt 1) { $lane = Join-Path $root "assets/models/night_alley/night_alley.gltf" }
        & "$tools/make_town.exe" --world $lane $town $folder $number
        if ($LASTEXITCODE) { throw "quarter $number for the world could not be made" }
    }
    $options += @("--model", $world, "--flight", "$folder/walk.txt", "--set", "time_of_day=15.5", "--set", "day_of_year=170", "--set", "day_speed=0",
                  "--set", "clouds=0.3", "--set", "haze=0.2", "--set", "cloud_shadows=1", "--set", "wind=1", "--set", "exposure=1", "--set", "auto_exposure=1",
                  "--set", "bloom=0.05", "--set", "steam=1", "--set", "particles=1", "--set", "people=1", "--set", "make_way=1")
} elseif ($Scene -in "town", "town-day") {
    $folder = Join-Path $root "assets/models/town"
    $model = "$folder/town.gltf"
    $person = Join-Path $root "assets/downloaded/town_person/town_person.gltf"
    if (Fits $person "assets/models/night_alley/night_alley.gltf", "assets/models/night_alley/night_alley.bin", "assets/models/town/town.gltf", "assets/models/town/town.bin", "assets/models/town/people.txt", "assets/models/town/free_ground.png") { $model = $person }
    if (-not (Test-Path (Join-Path $root "assets/downloaded/people/people.gltf"))) {
        Write-Host "Nobody is in the streets yet but two cats. To get the people, once: cmake -P scripts/fetch-people.cmake"
    }
    $options += @("--model", $model, "--set", "bloom=0.05", "--set", "auto_exposure=1", "--set", "steam=1", "--set", "particles=1", "--set", "wind=1", "--set", "people=1", "--set", "make_way=1")
    # By day it has just rained, and one walks along the long street.
    if ($Scene -eq "town-day") {
        $options += @("--flight", "$folder/walk.txt", "--set", "time_of_day=14", "--set", "day_speed=0", "--set", "clouds=0.4", "--set", "exposure=1.3")
    } else {
        $options += @("--environment", "$folder/town_sky.hdr", "--flight", "$folder/flight.txt",
                      "--set", "sun_strength=0", "--set", "exposure=1", "--set", "exposure_strength=0.3", "--set", "fog=0.04", "--set", "fog_height=6", "--set", "rain=1", "--set", "local_tone=0.5")
    }
} elseif ($Scene -notin "court", "court-dusk") {
    $folder = Join-Path $root "assets/models/night_alley"
    $model = "$folder/night_alley_walker.gltf"
    # A real person walks there once scripts/fetch-person.cmake has fetched him.
    $person = Join-Path $root "assets/downloaded/night_alley_person/night_alley_person.gltf"
    if ($Scene -eq "still") { $model = "$folder/night_alley.gltf" }
    elseif (Fits $person "assets/models/night_alley/night_alley.gltf", "assets/models/night_alley/night_alley.bin") { $model = $person }
    $options += @("--model", $model, "--set", "bloom=0.05", "--set", "fog_height=6", "--set", "steam=1",
                  "--set", "particles=1", "--set", "wind=1")
    # At dusk there is a real sky with clouds, and a day takes twelve minutes: first the sun sets.
    if ($Scene -eq "dusk") {
        $options += @("--set", "time_of_day=17.5", "--set", "day_speed=120", "--set", "north=100", "--set", "clouds=0.35", "--set", "stars=1",
                      "--set", "city_azimuth=180", "--set", "exposure=0.8", "--set", "auto_exposure=1", "--set", "exposure_strength=0.5", "--set", "fog=0.01")
    } else {
        # An eye that gets used to the dark, but only by a third of the way: night stays night.
        $options += @("--environment", "$folder/night_sky.hdr", "--set", "sun_strength=0", "--set", "exposure=1", "--set", "auto_exposure=1", "--set", "exposure_strength=0.3", "--set", "fog=0.04", "--set", "local_tone=0.5")
    }
    if ($Scene -in "lane", "flight") { $options += @("--set", "rain=1") }
    # The clock starts at second 3: before that, the man in the raincoat fills the picture with his back.
    $options += if ($Scene -in "lane", "dry", "dusk") { @("--camera", "0.1,1.15,4.9,0,-4", "--set", "time=3", "--set", "time=-1@1") } else { @("--flight", "$folder/flight.txt") }
} else {
    $options += @("--model", (Join-Path $root "assets/models/showcase/showcase_leaves.gltf"), "--camera", "4.2,1.65,3.75,50,-3",
                  "--set", "bloom=0.05", "--set", "particles=1")
    # At dusk the fire is the light of the court. The hour stands still.
    if ($Scene -eq "court-dusk") {
        $options += @("--set", "time_of_day=18.6", "--set", "day_speed=0", "--set", "clouds=0.35",
                      "--set", "exposure=1.3", "--set", "auto_exposure=1", "--set", "exposure_strength=0.5", "--set", "local_tone=0.2")
    } else {
        $options += @("--set", "sun_azimuth=62", "--set", "sun_elevation=60", "--set", "sun_size=0.53", "--set", "exposure=2.25")
    }
}
if ($More) { $options += $More }
& $program @options
exit $LASTEXITCODE
