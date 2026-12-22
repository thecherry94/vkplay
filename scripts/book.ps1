# Build the book from docs/book into build/book.
#   scripts/book.ps1          build
#   scripts/book.ps1 -Open    build, then show it in the browser
# Elsewhere: python3 tools/book/build_book.py
param([switch]$Open)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

# The python.exe that Windows ships only opens the Store, so ask each
# candidate for its version instead of trusting its name.
$python = $null
foreach ($candidate in 'python', 'python3', 'py') {
    if (-not (Get-Command $candidate -ErrorAction SilentlyContinue)) { continue }
    & $candidate -c 'import sys; sys.exit(sys.version_info < (3, 9))' 2>$null
    if ($LASTEXITCODE -eq 0) { $python = $candidate; break }
}
if (-not $python) {
    Write-Host 'book.ps1: Python 3.9 or newer is needed (winget install Python.Python.3.12).' -ForegroundColor Red
    exit 1
}
& $python -B (Join-Path $root 'tools/book/build_book.py')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Open) { Invoke-Item (Join-Path $root 'build/book/index.html') }
exit 0
