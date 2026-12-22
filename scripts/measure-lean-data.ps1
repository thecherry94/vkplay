# What leaner scene data brings on the GPU: Sponza at 1920x1080, with
# everything on, with each part switched off, and with an older program.
# Needs a release build and the downloaded models; about a minute.
#   scripts/measure-lean-data.ps1 [-Old <vkplay.exe from before>] [-Model <file>] [-Rounds 3]
# One program at a time uses the GPU, and the first failure ends it all.
param(
    [string]$Old = '',
    [string]$Model = '',
    [int]$Rounds = 3
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$new = Join-Path $root 'build/release/vkplay.exe'
if (-not $Model) { $Model = Join-Path $root 'assets/downloaded/Sponza/glTF/Sponza.gltf' }
foreach ($file in @($new, $Model) + @($Old | Where-Object { $_ })) {
    if (-not (Test-Path $file)) { Write-Host "missing: $file" -ForegroundColor Red; exit 1 }
}
$out = Join-Path $root 'build/release/lean-data'
New-Item -ItemType Directory -Force $out | Out-Null
$env:DISABLE_VULKAN_OBS_CAPTURE = 1

# Runs once; returns the passes' median times and the seconds from start to end.
function Measure-Run([string]$exe, [string[]]$settings, [int]$frames) {
    $json = Join-Path $out 'result.json'
    if (Test-Path $json) { Remove-Item $json }
    $arguments = @('--model', "`"$Model`"", '--size', '1920x1080', '--camera', '-8,1.7,0.3,-90,5',
                   '--frames', $frames, '--benchmark', "`"$json`"")
    foreach ($s in $settings) { $arguments += '--set', $s }
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $process = Start-Process $exe -ArgumentList $arguments -WorkingDirectory $out -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $out 'stdout.txt')
    $null = $process.Handle          # without this, ExitCode stays empty
    if (-not $process.WaitForExit(120000)) { Write-Host 'no end after 120 s; stopping here' -ForegroundColor Red; $process.Kill(); exit 1 }
    if ($process.ExitCode -ne 0) { Write-Host "exit code $($process.ExitCode): $exe $arguments" -ForegroundColor Red; exit 1 }
    $result = Get-Content $json -Raw | ConvertFrom-Json
    $row = @{ seconds = $clock.Elapsed.TotalSeconds - $result.frames * $result.wall_ms_per_frame / 1000 }
    foreach ($pass in $result.passes) { $row[$pass.name] = $pass.median_ms }
    $row
}

$cases = @()
if ($Old) { $cases += , @('before', $Old, @(), 300) }
$cases += , @('all of it', $new, @(), 300)
$cases += , @('textures not compressed', $new, @('compress_textures=0'), 300)
$cases += , @('order of the file', $new, @('mesh_order=0'), 300)
$cases += , @('depth pass reads everything', $new, @('lean_depth=0'), 300)
if ($Old) { $cases += , @('paths, before', $Old, @('renderer=1'), 60) }
$cases += , @('paths, all of it', $new, @('renderer=1'), 60)
$cases += , @('paths, not compressed', $new, @('renderer=1', 'compress_textures=0'), 60)

# The first start compresses the textures; that must not count.
$first = Measure-Run $new @() 10
$sizes = Get-Content (Join-Path $out 'vkplay.log') | Select-String 'scene data on the GPU|textures for the GPU'
$null = Measure-Run $new @('compress_textures=0') 10
Write-Host ('first start: {0:F1} s' -f $first.seconds)

# Round by round, not case by case: a laptop gets slower while it warms up.
$rows = @{}
foreach ($round in 1..$Rounds) {
    foreach ($case in $cases) { $rows[$case[0]] += , (Measure-Run $case[1] $case[2] $case[3]) }
}
$table = foreach ($case in $cases) {
    $runs = $rows[$case[0]]
    $line = [ordered]@{ case = $case[0] }
    foreach ($pass in @('frame', 'gbuffer', 'lighting', 'paths', 'seconds')) {
        $sorted = @($runs | ForEach-Object { $_[$pass] } | Where-Object { $null -ne $_ } | Sort-Object)
        $line[$pass] = if ($sorted.Count) { '{0:F3}' -f $sorted[[int][Math]::Floor($sorted.Count / 2)] } else { '-' }
    }
    [pscustomobject]$line
}
$table | Format-Table -AutoSize | Out-String | Write-Host
Write-Host 'passes in ms (median of the rounds), seconds: starting, loading and ending without the frames'
$sizes | ForEach-Object { $_.Line }

# A driver that had to be reset leaves its mark in the Windows log.
$since = (Get-Date).AddMinutes(-15)
$resets = @(Get-WinEvent -FilterHashtable @{ LogName = 'System'; StartTime = $since } -ErrorAction SilentlyContinue |
            Where-Object { $_.ProviderName -in 'Display', 'nvlddmkm' })
if ($resets.Count) { Write-Host "$($resets.Count) messages of the display driver in the Windows log!" -ForegroundColor Red; exit 1 }
exit 0
