# Opens one of our own scenes in a window, path-traced in real time.
#   scripts/show.ps1                 the lane at night with a little wind, walked through by itself
#   scripts/show.ps1 still           the same without wind
#   scripts/show.ps1 court           the dyer's court by day
# Hold the right mouse button to look, W A S D to move: that ends the walk,
# F2 starts it again. Esc closes. Further words go to vkplay as they are, for
# example: scripts/show.ps1 lane --set upscaler=2
param([ValidateSet("lane", "still", "court")][string]$Scene = "lane", [Parameter(ValueFromRemainingArguments)][string[]]$More)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$program = Join-Path $root "build/release/vkplay.exe"
if (-not (Test-Path $program)) { throw "Build it first: scripts/build.ps1 -Preset release" }

# One path per pixel, cleaned up and enlarged by Ray Reconstruction. Without
# DLSS the program takes our own denoiser and says so.
$options = @("--set", "renderer=2", "--set", "upscaler=3", "--set", "quality=1", "--size", "1920x1080")
if ($Scene -ne "court") {
    $folder = Join-Path $root "assets/models/night_alley"
    $file = if ($Scene -eq "still") { "night_alley.gltf" } else { "night_alley_moving.gltf" }
    $options += @("--model", "$folder/$file", "--environment", "$folder/night_sky.hdr", "--flight", "$folder/flight.txt",
                  "--set", "sun_strength=0", "--set", "exposure=1.5", "--set", "bloom=0.05", "--set", "fog=0.04", "--set", "fog_height=6",
                  "--set", "steam=1")
} else {
    $options += @("--model", (Join-Path $root "assets/models/showcase/showcase.gltf"), "--camera", "4.2,1.65,3.75,50,-3",
                  "--set", "sun_azimuth=62", "--set", "sun_elevation=40", "--set", "sun_size=0.53", "--set", "exposure=1.5")
}
if ($More) { $options += $More }
& $program @options
exit $LASTEXITCODE
