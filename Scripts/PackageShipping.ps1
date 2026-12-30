<#
.SYNOPSIS
    Validates, builds, cooks, packages (Win64 Development Smoke + Win64 Shipping .pak),
    verifies standalone runtime LoadMap/FPS from .pak, and enforces KNOWN-BAD-RED cook map checks.
#>
param(
    [switch]$SelfTest,
    [switch]$SkipDevSmoke
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$UProject = Join-Path $ProjectRoot "SecondLook.uproject"
$UeRoot = "I:\Tools\UE_5.9_Src"
$DefaultGameIni = Join-Path $ProjectRoot "Config\DefaultGame.ini"

$env:TEMP = "I:\Tools\Temp"
$env:TMP = "I:\Tools\Temp"
$env:LOCALAPPDATA = "I:\Tools\LocalAppData"
$env:UE_LocalDataCachePath = "I:\Tools\UE_DDC"
$env:uebp_LogFolder = Join-Path $ProjectRoot "Saved\Logs\UAT"
New-Item -ItemType Directory -Force -Path $env:uebp_LogFolder | Out-Null

function Test-CookMapCoverage {
    param([string]$IniText)
    $HasMenu = ($IniText -match '\+MapsToCook=\(FilePath="/Game/Maps/L_MainMenu"\)')
    $HasHouse = ($IniText -match '\+MapsToCook=\(FilePath="/Game/Maps/L_SuburbanHouse"\)')
    if (-not $HasMenu -or -not $HasHouse) {
        Write-Host "COOK_MAP_CHECK_FAIL: Missing required cook maps (L_MainMenu=$HasMenu, L_SuburbanHouse=$HasHouse)"
        return $false
    }
    return $true
}

if ($SelfTest) {
    $BrokenIni = '+MapsToCook=(FilePath="/Game/Maps/L_MainMenu")'
    if (Test-CookMapCoverage -IniText $BrokenIni) {
        Write-Error "KNOWN-BAD-RED FAILED: Omitting L_SuburbanHouse from MapsToCook was not rejected!"
        exit 1
    }
    $RealIni = Get-Content -Raw $DefaultGameIni
    if (-not (Test-CookMapCoverage -IniText $RealIni)) {
        Write-Error "Real DefaultGame.ini missing required MapsToCook entries!"
        exit 1
    }
    Write-Host "KNOWN-BAD-RED PASSED: Cook map coverage guard caught missing L_SuburbanHouse cleanly."
    exit 0
}

$IniRaw = Get-Content -Raw $DefaultGameIni
if (-not (Test-CookMapCoverage -IniText $IniRaw)) { exit 1 }

# 1. Validate project content
& "$UeRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$UProject" -run=DataValidation -unattended -nop4 -nosplash -NullRHI -abslog="$ProjectRoot\Saved\Logs\Pack_DataValidation.log"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 2. Build standalone Win64 Development & Shipping C++ targets with safe UBT flags
foreach ($TargetCfg in @(
    @{ Target = "SecondLookEditor"; Cfg = "Development" },
    @{ Target = "SecondLook";       Cfg = "Development" },
    @{ Target = "SecondLook";       Cfg = "Shipping" }
)) {
    Write-Host "=== Building $($TargetCfg.Target) Win64 $($TargetCfg.Cfg) ==="
    & "$UeRoot\Engine\Build\BatchFiles\Build.bat" $TargetCfg.Target Win64 $TargetCfg.Cfg -Project="$UProject" -WaitMutex -FromMsBuild -NoUBA -NoAdaptiveUnity -DisableAdaptiveUnity -MaxParallelActions=5
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$MapArg = "/Game/Maps/L_MainMenu+/Game/Maps/L_SuburbanHouse"

# 3. Stage & test Development .pak build for LoadMap, zero missing assets, and 60+ FPS out of .pak
if (-not $SkipDevSmoke) {
    $DevArchive = Join-Path $ProjectRoot "Builds_DevSmoke"
    Write-Host "=== RunUAT BuildCookRun (Win64 Development Smoke .pak) ==="
    & "$UeRoot\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -nocompileuat -NoCompile -noturnkeyvariables -nocompileeditor -project="$UProject" -noP4 -platform=Win64 -clientconfig=Development -skipbuild -cook -stage -pak -archive -archivedirectory="$DevArchive" -map="$MapArg" -utf8output
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $DevExe = Join-Path $DevArchive "Windows\SecondLook.exe"
    $DevInnerExe = Join-Path $DevArchive "Windows\SecondLook\Binaries\Win64\SecondLook.exe"
    if (-not (Test-Path $DevExe) -or -not (Test-Path $DevInnerExe)) { Write-Error "Missing Development smoke binaries at $DevExe / $DevInnerExe"; exit 1 }

    # 3a. Verify GameDefaultMap loads L_MainMenu cleanly
    $LogMenu = Join-Path $ProjectRoot "Saved\Logs\DevSmoke_MainMenu.log"
    Remove-Item -Force -ErrorAction SilentlyContinue $LogMenu
    $ProcMenu = Start-Process -FilePath $DevInnerExe -ArgumentList @(
        "-csvprofile", "-unattended", "-nop4", "-nosplash", "-windowed", "-ResX=1280", "-ResY=720", "-NoTurnkey",
        "-ExecCmds=`"r.VSync 0, t.MaxFPS 0, csvprofile EXITONCOMPLETION, csvprofile FRAMES=35`"",
        "-abslog=`"$LogMenu`""
    ) -PassThru
    $DeadMenu = (Get-Date).AddSeconds(90)
    while ((Get-Date) -lt $DeadMenu -and -not $ProcMenu.HasExited) { Start-Sleep -Seconds 1 }
    if (-not $ProcMenu.HasExited) { Stop-Process -Id $ProcMenu.Id -Force; Write-Error "DevSmoke MainMenu timed out!"; exit 1 }

    $MenuLogTxt = Get-Content -Raw $LogMenu
    if ($MenuLogTxt -notmatch "LoadMap:\s*/Game/Maps/L_MainMenu") { Write-Error "DevSmoke failed to LoadMap L_MainMenu!"; exit 1 }
    if ($MenuLogTxt -match "(Fatal error:|Error:.*Failed to load)") { Write-Error "DevSmoke MainMenu logged asset/fatal errors!"; exit 1 }
    Write-Host "DEV_SMOKE_MAINMENU_OK=1"

    # 3b. Verify L_SuburbanHouse loads cleanly from .pak & hits 60+ FPS (<= 16.67ms avg)
    $LogHouse = Join-Path $ProjectRoot "Saved\Logs\DevSmoke_House.log"
    Remove-Item -Force -ErrorAction SilentlyContinue $LogHouse
    $DevCsvDir = Join-Path $DevArchive "Windows\SecondLook\Saved\Profiling\CSV"
    if (Test-Path $DevCsvDir) { Get-ChildItem $DevCsvDir -Filter "*.csv" | Remove-Item -Force -ErrorAction SilentlyContinue }

    $ProcHouse = Start-Process -FilePath $DevInnerExe -ArgumentList @(
        "/Game/Maps/L_SuburbanHouse", "-csvprofile", "-unattended", "-nop4", "-nosplash", "-windowed", "-ResX=1920", "-ResY=1080", "-NoTurnkey",
        "-ExecCmds=`"r.VSync 0, t.MaxFPS 0, csvprofile EXITONCOMPLETION, csvprofile FRAMES=150`"",
        "-abslog=`"$LogHouse`""
    ) -PassThru
    $DeadHouse = (Get-Date).AddSeconds(90)
    while ((Get-Date) -lt $DeadHouse -and -not $ProcHouse.HasExited) { Start-Sleep -Seconds 1 }
    if (-not $ProcHouse.HasExited) { Stop-Process -Id $ProcHouse.Id -Force; Write-Error "DevSmoke House timed out!"; exit 1 }

    $HouseLogTxt = Get-Content -Raw $LogHouse
    if ($HouseLogTxt -notmatch "LoadMap:\s*/Game/Maps/L_SuburbanHouse") { Write-Error "DevSmoke failed to LoadMap L_SuburbanHouse!"; exit 1 }
    if ($HouseLogTxt -match "(Fatal error:|Error:.*Failed to load)") { Write-Error "DevSmoke House logged asset/fatal errors!"; exit 1 }

    $DevCsv = Get-ChildItem $DevCsvDir -Filter "*.csv" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $DevCsv) { Write-Error "DevSmoke House produced no CSV profile under $DevCsvDir"; exit 1 }
    $CsvLines = [System.IO.File]::ReadAllLines($DevCsv.FullName)
    $Hdr = $CsvLines[0].Split(",")
    $FIdx = -1
    for ($i = 0; $i -lt $Hdr.Count; $i++) { if ($Hdr[$i].Trim() -match "^FrameTime$") { $FIdx = $i; break } }
    $Vals = @()
    for ($r = 26; $r -lt $CsvLines.Count; $r++) {
        $Cols = $CsvLines[$r].Split(",")
        if ($FIdx -ge 0 -and $FIdx -lt $Cols.Count) {
            $V = 0.0
            if ([double]::TryParse($Cols[$FIdx], [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$V) -and $V -gt 0.0) { $Vals += $V }
        }
    }
    $Sorted = $Vals | Sort-Object
    $AvgMs = ($Vals | Measure-Object -Average).Average
    $P95Ms = $Sorted[[Math]::Min($Sorted.Count - 1, [Math]::Floor($Sorted.Count * 0.95))]
    Write-Host ("DEV_PAK_FPS_CHECK: count={0} avg={1:N2}ms p95={2:N2}ms" -f $Vals.Count, $AvgMs, $P95Ms)
    if ($AvgMs -gt 16.67 -or $P95Ms -gt 22.00) { Write-Error "Packaged .pak FPS budget exceeded!"; exit 1 }
    Write-Host "DEV_SMOKE_HOUSE_OK=1"
}

# 4. Cook, Stage, Pak & Archive Win64 Shipping Build to Builds/Windows/
$ShipArchive = Join-Path $ProjectRoot "Builds"
Write-Host "=== RunUAT BuildCookRun (Win64 Shipping .pak) ==="
& "$UeRoot\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -nocompileuat -NoCompile -noturnkeyvariables -nocompileeditor -project="$UProject" -noP4 -platform=Win64 -clientconfig=Shipping -skipbuild -cook -stage -pak -archive -archivedirectory="$ShipArchive" -map="$MapArg" -utf8output
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$ShipExe = Join-Path $ShipArchive "Windows\SecondLook.exe"
$PakFiles = Get-ChildItem (Join-Path $ShipArchive "Windows\SecondLook\Content\Paks") -Filter "*.pak" -ErrorAction SilentlyContinue
if (-not (Test-Path $ShipExe) -or -not $PakFiles) {
    Write-Error "Shipping archive incomplete (Exe=$ShipExe, Paks=$($PakFiles.Count))"
    exit 1
}
Write-Host ("SHIPPING_ARCHIVE_OK=1 exe={0} paks={1}" -f $ShipExe, $PakFiles.Count)

# 5. Launch Shipping standalone executable smoke test
$ProcShip = Start-Process -FilePath $ShipExe -ArgumentList @("-WINDOWED", "-ResX=1280", "-ResY=720", "-NoLiveCoding") -PassThru
Start-Sleep -Seconds 6
if ($ProcShip.HasExited) {
    Write-Error "Shipping standalone SecondLook.exe exited prematurely (code $($ProcShip.ExitCode))!"
    exit 1
}
Write-Host "SHIPPING_STANDALONE_LAUNCH_OK=1 (alive cleanly for 6s)"
Stop-Process -Id $ProcShip.Id -Force -ErrorAction SilentlyContinue
Get-Process -Name "SecondLook-Win64-Shipping" -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue

Write-Host "SECONDLOOK_SHIPPING_PIPELINE_OK=1"
