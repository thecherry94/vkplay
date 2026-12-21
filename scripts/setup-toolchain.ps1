# Install everything needed to build vkplay on a fresh Windows machine.
# Safe to re-run: anything already present is skipped.
# Each installer raises a UAC prompt. Visual Studio must be closed.
$ErrorActionPreference = 'Stop'

function Install-WingetPackage([string]$Id) {
    winget list --id $Id --exact --source winget --disable-interactivity | Out-Null
    if ($LASTEXITCODE -eq 0) { Write-Host "ok       $Id"; return }
    Write-Host "install  $Id"
    winget install --id $Id --exact --source winget --silent `
        --accept-package-agreements --accept-source-agreements --disable-interactivity
    if ($LASTEXITCODE -ne 0) { throw "winget install $Id failed with exit code $LASTEXITCODE" }
}

Install-WingetPackage 'Ninja-build.Ninja'
Install-WingetPackage 'Kitware.CMake'
Install-WingetPackage 'KhronosGroup.VulkanSDK'      # validation layers, slangc, headers
Install-WingetPackage 'BaldurKarlsson.RenderDoc'

# MSVC + Windows SDK: add "Desktop development with C++" to the existing
# Visual Studio install.
$installerDir = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
$vswhere = Join-Path $installerDir 'vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Visual Studio is not installed (vswhere.exe not found).' }

$withCpp = & $vswhere -latest -prerelease -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($withCpp) {
    Write-Host "ok       C++ tools in $withCpp"
}
else {
    $vs = & $vswhere -latest -prerelease -products * -property installationPath
    if (-not $vs) { throw 'No Visual Studio installation found.' }
    if (Get-Process devenv -ErrorAction SilentlyContinue) {
        throw 'Visual Studio is running. Close it and run this script again (installer error 8006 otherwise).'
    }
    Write-Host "install  C++ workload into $vs"
    $p = Start-Process -FilePath (Join-Path $installerDir 'setup.exe') -Verb RunAs -Wait -PassThru -ArgumentList @(
        'modify', '--installPath', "`"$vs`"",
        '--add', 'Microsoft.VisualStudio.Workload.NativeDesktop',
        '--includeRecommended', '--passive', '--norestart')
    # 3010 = success, reboot recommended.
    if ($p.ExitCode -ne 0 -and $p.ExitCode -ne 3010) { throw "Visual Studio installer failed with exit code $($p.ExitCode)" }
}

Write-Host 'Toolchain ready. Build with scripts/build.ps1.'
