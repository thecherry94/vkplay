# Configure and build vkplay from a plain PowerShell.
#   scripts/build.ps1                    debug build
#   scripts/build.ps1 -Test              debug build + tests
#   scripts/build.ps1 -Preset release    release build
#   scripts/build.ps1 -Preset release -Demos    only what show.ps1 and the scripts that fetch people need, no tests
#   scripts/build.ps1 -Clean             wipe the preset's build directory first
param(
    [ValidateSet('debug', 'release')][string]$Preset = 'debug',
    [switch]$Test,
    [switch]$Demos,
    [switch]$Clean
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

# book-begin: registry-path
# Shells started before the toolchain was installed do not see the new PATH
# or VULKAN_SDK, so read both from the registry.
# Only when something is actually missing, so that repeated builds in one
# session do not make PATH longer each time.
$toolsOnPath = (Get-Command cmake.exe -ErrorAction SilentlyContinue) -and
               (Get-Command ninja.exe -ErrorAction SilentlyContinue)
if (-not $toolsOnPath) {
    $env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' +
                [Environment]::GetEnvironmentVariable('Path', 'User') + ';' + $env:Path
}
# book-end: registry-path
if (-not $env:VULKAN_SDK) {
    $env:VULKAN_SDK = [Environment]::GetEnvironmentVariable('VULKAN_SDK', 'Machine')
}
if (-not $env:VULKAN_SDK -or -not (Test-Path $env:VULKAN_SDK)) {
    Write-Host 'build.ps1: VULKAN_SDK is not set. Run scripts/setup-toolchain.ps1.' -ForegroundColor Red
    exit 1
}

# book-begin: msvc-environment
# Load the x64 MSVC environment (compiler, linker, Windows SDK).
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = $null
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -prerelease -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
    if (-not $vs) {
        Write-Host 'build.ps1: no Visual Studio with the C++ tools found. Run scripts/setup-toolchain.ps1.' -ForegroundColor Red
        exit 1
    }
    $env:Path += ';' + (Split-Path -Parent $vswhere)   # VsDevCmd calls vswhere itself
    Import-Module (Join-Path $vs 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
}
# book-end: msvc-environment

Push-Location $root
try {
    if ($Clean) {
        $dir = Join-Path $root "build\$Preset"
        if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    }
    # New shaders beside an old program made a card read wrong addresses on 2026-12-24. So nothing is drawn
    # (show.ps1, tools/run/card.py) while this file is there: it goes when a build has succeeded.
    $unfinished = Join-Path $root "build\$Preset\unfinished"
    New-Item -ItemType File -Force $unfinished | Out-Null
    cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    # After -Demos the tests are older than the shaders, so none may run until all has been built (tools/run/suite.py looks).
    $testsOld = Join-Path $root "build\$Preset\tests-old"
    if ($Demos) {
        New-Item -ItemType File -Force $testsOld | Out-Null
        cmake --build --preset $Preset --target vkplay make_land make_people make_town make_night_alley
    } else {
        cmake --build --preset $Preset
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Remove-Item $unfinished
    if ($Demos) { exit 0 }
    if (Test-Path $testsOld) { Remove-Item $testsOld }
    if ($Test) {
        ctest --preset $Preset --parallel 1
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
}
finally {
    Pop-Location
}
exit 0
