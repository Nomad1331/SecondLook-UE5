<#
.SYNOPSIS
    Measures real DX12 frame time via UE 5.9 csvprofile on L_BenchmarkHouse against the <= 16.67 ms (60 FPS) budget.
    Supports -SelfTest to prove KNOWN-BAD-RED detection on a planted 25.0 ms frame regression.
#>
param(
    [string]$MapName = "/Game/Maps/L_BenchmarkHouse",
    [double]$MaxAvgMs = 16.67,
    [double]$MaxP95Ms = 22.00,
    [switch]$SelfTest
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$UProject = Join-Path $ProjectRoot "SecondLook.uproject"
$UeExe = "I:\Tools\UE_5.9_Src\Engine\Binaries\Win64\UnrealEditor.exe"
$CsvDir = Join-Path $ProjectRoot "Saved\Profiling\CSV"

function Evaluate-CsvSamples {
    param([double[]]$SamplesMs, [double]$AvgCap, [double]$P95Cap)
    if (-not $SamplesMs -or $SamplesMs.Count -eq 0) {
        Write-Error "No FrameTime samples captured!"
        return $false
    }
    $Sorted = $SamplesMs | Sort-Object
    $Avg = ($SamplesMs | Measure-Object -Average).Average
    $P95Idx = [Math]::Min($Sorted.Count - 1, [Math]::Floor($Sorted.Count * 0.95))
    $P95 = $Sorted[$P95Idx]
    Write-Host ("FRAME_BUDGET: count={0} avg={1:N2}ms (cap {2:N2}ms) p95={3:N2}ms (cap {4:N2}ms)" -f $SamplesMs.Count, $Avg, $AvgCap, $P95, $P95Cap)
    return ($Avg -le $AvgCap -and $P95 -le $P95Cap)
}

if ($SelfTest) {
    $BadSamples = @(12.0, 24.5, 25.0, 26.2, 25.4)
    if (Evaluate-CsvSamples -SamplesMs $BadSamples -AvgCap $MaxAvgMs -P95Cap $MaxP95Ms) {
        Write-Error "KNOWN-BAD-RED FAILED: Frame profiler passed 25ms slow samples!"
        exit 1
    }
    Write-Host "KNOWN-BAD-RED PASSED: Frame budget profiler cleanly rejected 25.0ms regression."
    exit 0
}

$env:TEMP = "I:\Tools\Temp"
$env:TMP = "I:\Tools\Temp"
$env:LOCALAPPDATA = "I:\Tools\LocalAppData"
$env:UE_LocalDataCachePath = "I:\Tools\UE_DDC"

if (Test-Path $CsvDir) {
    Get-ChildItem $CsvDir -Filter "*.csv" | Remove-Item -Force -ErrorAction SilentlyContinue
}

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

$CsvFile = Get-ChildItem $CsvDir -Filter "*.csv" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $CsvFile) {
    Write-Error "Missing CSV profile under $CsvDir"
    exit 1
}

$Rows = Import-Csv $CsvFile.FullName | Select-Object -Skip 25
$FrameValues = @()
$SampleRow = $Rows | Select-Object -First 1
$ColName = $null
if ($SampleRow) {
    foreach ($P in $SampleRow.PSObject.Properties.Name) {
        if ($P -match "^(FrameTime|Total)$") { $ColName = $P; break }
    }
    if (-not $ColName) {
        foreach ($P in $SampleRow.PSObject.Properties.Name) {
            if ($P -match "FrameTime") { $ColName = $P; break }
        }
    }
}
foreach ($R in $Rows) {
    $Val = 0.0
    if ($ColName -and [double]::TryParse($R.$ColName, [ref]$Val) -and $Val -gt 0.0) {
        $FrameValues += $Val
    }
}
Write-Host ("CSV_PROFILE: file={0} column={1}" -f $CsvFile.Name, $ColName)

if (-not (Evaluate-CsvSamples -SamplesMs $FrameValues -AvgCap $MaxAvgMs -P95Cap $MaxP95Ms)) {
    exit 1
}
Write-Host "FRAME_BUDGET_OK=1"
