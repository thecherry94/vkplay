# build.ps1 must be safe to run many times in one PowerShell session:
# the environment it sets up must not grow from run to run.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tests/build_env_test.ps1
$build = Join-Path (Split-Path -Parent $PSScriptRoot) 'scripts\build.ps1'
& $build | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Host "FAIL first build exited $LASTEXITCODE"; exit 1 }
$first = $env:Path.Length
& $build | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Host "FAIL second build exited $LASTEXITCODE"; exit 1 }
$second = $env:Path.Length
if ($second -ne $first) { Write-Host "FAIL PATH grew from $first to $second characters"; exit 1 }
Write-Host "ok: PATH stable at $first characters"
exit 0
