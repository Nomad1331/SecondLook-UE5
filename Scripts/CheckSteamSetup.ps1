<#
.SYNOPSIS
    Validates SteamPipe VDF build scripts via steam-publish/scripts/check_steam_build.py --strict
    plus KNOWN-BAD-RED malformed VDF check.
#>
param(
    [switch]$SelfTest
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$env:TEMP = "I:\Tools\Temp"
$env:TMP = "I:\Tools\Temp"
$env:LOCALAPPDATA = "I:\Tools\LocalAppData"

$CheckPy = Join-Path $ProjectRoot ".agents\skills\steam-publish\scripts\check_steam_build.py"
$AppVdf = Join-Path $ProjectRoot "Steam\app_build.vdf"

if (-not (Test-Path $CheckPy)) {
    Write-Error "Missing check_steam_build.py at $CheckPy"
    exit 1
}

if ($SelfTest) {
    $BadVdf = Join-Path $env:TEMP "bad_app_selftest.vdf"
    Set-Content -Path $BadVdf -Value '"AppBuild" { "AppID" "480" }'
    python "$CheckPy" "$BadVdf"
    $BadExit = $LASTEXITCODE
    Remove-Item -Force -ErrorAction SilentlyContinue $BadVdf
    if ($BadExit -eq 0) {
        Write-Error "KNOWN-BAD-RED FAILED: check_steam_build.py accepted AppBuild missing Depots block!"
        exit 1
    }
    Write-Host "KNOWN-BAD-RED PASSED: check_steam_build.py rejected malformed VDF missing Depots (exit $BadExit)."
    exit 0
}

New-Item -ItemType Directory -Force -Path (Join-Path $ProjectRoot "Saved\SteamPipeOutput") | Out-Null

python "$CheckPy" "$AppVdf" --strict
if ($LASTEXITCODE -ne 0) {
    Write-Error "SteamPipe VDF validation failed (--strict exit $LASTEXITCODE)."
    exit $LASTEXITCODE
}

Write-Host "STEAMPipe_VDF_OK=1"
