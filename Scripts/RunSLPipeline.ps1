<#
.SYNOPSIS
    Runs compile, DataValidation, Automation tests, and log hygiene check (including KNOWN-BAD-RED -SelfTest).
#>
param(
    [switch]$SkipCompile,
    [switch]$SkipMapBuild,
    [string]$MapScript = "BuildHouseLevel.py",
    [switch]$SelfTest
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$UProject = Join-Path $ProjectRoot "SecondLook.uproject"
$UeRoot = "I:\Tools\UE_5.9_Src"

$env:TEMP = "I:\Tools\Temp"
$env:TMP = "I:\Tools\Temp"
$env:LOCALAPPDATA = "I:\Tools\LocalAppData"
$env:UE_LocalDataCachePath = "I:\Tools\UE_DDC"

function Test-CleanLog {
    param([string[]]$Paths)
    $BadPatterns = "missing.*usage flag", "needed to set usage flag", "Failed to compile Material", "Default Material will be used", "MapCheck: Warning", "No SkeletalMesh", "Fatal error:"
    $Hits = Select-String -Path $Paths -Pattern $BadPatterns -ErrorAction SilentlyContinue
    if ($Hits) {
        $Hits | ForEach-Object { Write-Host "LOG_HYGIENE_FAIL: $($_.Filename):$($_.LineNumber): $($_.Line)" }
        return $false
    }
    return $true
}

if ($SelfTest) {
    $Dummy = Join-Path $env:TEMP "sl_selftest_bad.log"
    Set-Content -Path $Dummy -Value "[2026.12.29] LogMaterial: Warning: Material M_Bad was missing the usage flag Nanite"
    $PassedClean = Test-CleanLog -Paths @($Dummy)
    Remove-Item -Force -ErrorAction SilentlyContinue $Dummy
    if ($PassedClean) {
        Write-Error "KNOWN-BAD-RED FAILED: Log scanner failed to catch planted warning!"
        exit 1
    }
    Write-Host "KNOWN-BAD-RED PASSED: Log hygiene scanner caught planted warning cleanly."
    exit 0
}

if (-not $SkipCompile) {
    & "$UeRoot\Engine\Build\BatchFiles\Build.bat" SecondLookEditor Win64 Development -Project="$UProject" -WaitMutex -FromMsBuild -NoUBA -NoAdaptiveUnity -DisableAdaptiveUnity
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if (-not $SkipMapBuild) {
    & "$UeRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$UProject" -ExecutePythonScript="$ProjectRoot\Scripts\$MapScript" -AllowCommandletRendering -nop4 -nosplash -unattended -abslog="$ProjectRoot\Saved\Logs\HouseMapBuild.log"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& "$UeRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$UProject" -run=DataValidation -unattended -nop4 -nosplash -NullRHI -abslog="$ProjectRoot\Saved\Logs\DataValidation.log"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& "$UeRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$UProject" -ExecCmds="Automation RunTests SecondLook; Quit" -NullRHI -NoSound -unattended -nop4 -nosplash -abslog="$ProjectRoot\Saved\Logs\AutomationCore.log"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$Logs = @("$ProjectRoot\Saved\Logs\DataValidation.log", "$ProjectRoot\Saved\Logs\AutomationCore.log")
foreach ($OptLog in @("HouseMapBuild.log", "Phase5Build.log", "FrameBudget.log", "Phase2Capture.log", "Phase3Capture.log", "Phase4Capture.log", "Phase5Capture.log", "Phase6MultiRes.log", "Phase6ViralClips.log")) {
    $P = Join-Path "$ProjectRoot\Saved\Logs" $OptLog
    if (Test-Path $P) { $Logs += $P }
}

if (-not (Test-CleanLog -Paths $Logs)) {
    exit 1
}

Write-Host "SECONDLOOK_PIPELINE_OK=1"
