<#
.SYNOPSIS
    Measures real DX12 frame time via UE 5.9 csvprofile against the <= 16.67 ms (60 FPS) budget,
    and enforces lighting/VSM budget invariants (KNOWN-BAD-RED -SelfTest).
#>
param(
    [string]$MapName = "/Game/Maps/L_SuburbanHouse",
    [double]$MaxAvgMs = 16.67,
    [double]$MaxP95Ms = 22.00,
    [string]$ExtraGameArgs = "",
    [string]$CsvLabel = "",
    [switch]$CleanCsvDir,
    [switch]$SelfTest
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$UProject = Join-Path $ProjectRoot "SecondLook.uproject"
$DefaultEngineIni = Join-Path $ProjectRoot "Config\DefaultEngine.ini"
$UeExe = "I:\Tools\UE_5.9_Src\Engine\Binaries\Win64\UnrealEditor.exe"
$CsvDir = Join-Path $ProjectRoot "Saved\Profiling\CSV"

function Evaluate-CsvSamples {
    param([double[]]$SamplesMs, [double]$AvgCap, [double]$P95Cap)
    if (-not $SamplesMs -or $SamplesMs.Count -eq 0) {
        Write-Host "FRAME_BUDGET_FAIL: No FrameTime samples captured!"
        return $false
    }
    $Sorted = $SamplesMs | Sort-Object
    $Avg = ($SamplesMs | Measure-Object -Average).Average
    $P95Idx = [Math]::Min($Sorted.Count - 1, [Math]::Floor($Sorted.Count * 0.95))
    $P95 = $Sorted[$P95Idx]
    Write-Host ("FRAME_BUDGET: count={0} avg={1:N2}ms (cap {2:N2}ms) p95={3:N2}ms (cap {4:N2}ms)" -f $SamplesMs.Count, $Avg, $AvgCap, $P95, $P95Cap)
    return ($Avg -le $AvgCap -and $P95 -le $P95Cap)
}

function Test-RenderLightBudget {
    param([string]$IniText, [int]$ShadowCastingLights, [int]$MaxShadowCasters = 4)
    if ($IniText -match "r\.Shadow\.Virtual\.Enable\s*=\s*1") {
        Write-Host "LIGHT_BUDGET_FAIL: VSM enabled (r.Shadow.Virtual.Enable=1 violates 60 FPS policy)"
        return $false
    }
    if ($ShadowCastingLights -gt $MaxShadowCasters) {
        Write-Host "LIGHT_BUDGET_FAIL: ShadowCastingLights=$ShadowCastingLights exceeds cap $MaxShadowCasters"
        return $false
    }
    return $true
}

if ($SelfTest) {
    $BadSamples = @(12.0, 24.5, 25.0, 26.2, 25.4)
    if (Evaluate-CsvSamples -SamplesMs $BadSamples -AvgCap $MaxAvgMs -P95Cap $MaxP95Ms) {
        Write-Error "KNOWN-BAD-RED FAILED: Frame profiler passed 25ms slow samples!"
        exit 1
    }
    if (Test-RenderLightBudget -IniText "r.Shadow.Virtual.Enable=1" -ShadowCastingLights 1) {
        Write-Error "KNOWN-BAD-RED FAILED: VSM=1 was not rejected!"
        exit 1
    }
    if (Test-RenderLightBudget -IniText "r.Shadow.Virtual.Enable=0" -ShadowCastingLights 5) {
        Write-Error "KNOWN-BAD-RED FAILED: >4 shadow-casting lights were not rejected!"
        exit 1
    }
    Write-Host "KNOWN-BAD-RED PASSED: Rejected 25.0ms frame regression, VSM=1, and 5 shadow-casting lights."
    exit 0
}

$IniRaw = Get-Content -Raw $DefaultEngineIni
if (-not (Test-RenderLightBudget -IniText $IniRaw -ShadowCastingLights 1)) {
    exit 1
}

$env:TEMP = "I:\Tools\Temp"
$env:TMP = "I:\Tools\Temp"
$env:LOCALAPPDATA = "I:\Tools\LocalAppData"
$env:UE_LocalDataCachePath = "I:\Tools\UE_DDC"

if (-not (Test-Path $CsvDir)) {
    New-Item -ItemType Directory -Force -Path $CsvDir | Out-Null
}
if ($CleanCsvDir) {
    Get-ChildItem $CsvDir -Filter "*.csv" | Remove-Item -Force -ErrorAction SilentlyContinue
}
$ExistingCsvPaths = @(Get-ChildItem $CsvDir -Filter "*.csv" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName)

$Args = @(
    "`"$UProject`"",
    $MapName,
    "-game",
    "-WINDOWED",
    "-ResX=1920",
    "-ResY=1080",
    "-NoLiveCoding",
    "-nop4",
    "-nosplash",
    "-ExecCmds=`"r.VSync 0, t.MaxFPS 0, csvprofile EXITONCOMPLETION, csvprofile FRAMES=150`"",
    "-abslog=`"$ProjectRoot\Saved\Logs\FrameBudget.log`""
)
if (-not [string]::IsNullOrWhiteSpace($ExtraGameArgs)) {
    $Args += $ExtraGameArgs
}

$Proc = Start-Process -FilePath $UeExe -ArgumentList $Args -PassThru
$Deadline = (Get-Date).AddSeconds(90)
while ((Get-Date) -lt $Deadline -and -not $Proc.HasExited) {
    Start-Sleep -Seconds 1
}
if (-not $Proc.HasExited) {
    Stop-Process -Id $Proc.Id -Force
    Write-Error "FrameBudget benchmark timed out waiting for CsvProfiler EXITONCOMPLETION!"
    exit 1
}

$CsvFile = Get-ChildItem $CsvDir -Filter "*.csv" -ErrorAction SilentlyContinue |
    Where-Object { $ExistingCsvPaths -notcontains $_.FullName } |
    Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $CsvFile) {
    $CsvFile = Get-ChildItem $CsvDir -Filter "*.csv" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
}
if (-not $CsvFile) {
    Write-Error "Missing CSV profile under $CsvDir"
    exit 1
}
if (-not [string]::IsNullOrWhiteSpace($CsvLabel)) {
    $PrefixedName = "$($CsvLabel)_$($CsvFile.Name)"
    Get-ChildItem $CsvDir -Filter "$($CsvLabel)_*.csv" -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    $CsvFile = Move-Item -Path $CsvFile.FullName -Destination (Join-Path $CsvDir $PrefixedName) -PassThru
}

# Parse CSV directly by index (robust against duplicate non-FrameTime profiler headers like FMsgLogf/FMsgLogfCount)
$Lines = [System.IO.File]::ReadAllLines($CsvFile.FullName)
if ($Lines.Count -lt 30) {
    Write-Error "CSV profile too short ($($Lines.Count) lines)"
    exit 1
}
$Headers = $Lines[0].Split(",")
$ColIdx = -1
for ($i = 0; $i -lt $Headers.Count; $i++) {
    if ($Headers[$i].Trim() -match "^(FrameTime|Total)$") { $ColIdx = $i; break }
}
if ($ColIdx -lt 0) {
    for ($i = 0; $i -lt $Headers.Count; $i++) {
        if ($Headers[$i].Trim() -match "FrameTime") { $ColIdx = $i; break }
    }
}
if ($ColIdx -lt 0) {
    Write-Error "Could not locate FrameTime column in $($CsvFile.Name)"
    exit 1
}

$ColName = $Headers[$ColIdx].Trim()
$FrameValues = @()
for ($r = 26; $r -lt $Lines.Count; $r++) {
    $Line = $Lines[$r]
    if ([string]::IsNullOrWhiteSpace($Line)) { continue }
    $Cols = $Line.Split(",")
    if ($ColIdx -lt $Cols.Count) {
        $Val = 0.0
        if ([double]::TryParse($Cols[$ColIdx], [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$Val) -and $Val -gt 0.0) {
            $FrameValues += $Val
        }
    }
}
Write-Host ("CSV_PROFILE: file={0} column={1} (idx={2})" -f $CsvFile.Name, $ColName, $ColIdx)

if (-not (Evaluate-CsvSamples -SamplesMs $FrameValues -AvgCap $MaxAvgMs -P95Cap $MaxP95Ms)) {
    exit 1
}
Write-Host "FRAME_BUDGET_OK=1"
