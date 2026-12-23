# no_updater.ps1 <vkplay.exe> <folder>: a start without DLSS must not wake NVIDIA's library. Whoever
# asks it anything starts nvngx_update.exe, several times, and these may outlive us by an hour.
param([string]$Program, [string]$Folder)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $Folder | Out-Null
$begin = Get-Date
$run = Start-Process $Program -ArgumentList "--size 320x180 --frames 2 --screenshot $Folder/picture.png" -WorkingDirectory $Folder -WindowStyle Hidden -PassThru
$null = $run.Handle    # or the exit code is lost
if (-not $run.WaitForExit(60000)) { $run.Kill(); throw "the program did not end" }
$woken = @(Get-CimInstance Win32_Process -Filter "Name='nvngx_update.exe'" | Where-Object { $_.ParentProcessId -eq $run.Id -and $_.CreationDate -ge $begin }).Count
"exit code $($run.ExitCode), updaters woken: $woken"
if ($run.ExitCode -ne 0 -or $woken -ne 0) { exit 1 }
