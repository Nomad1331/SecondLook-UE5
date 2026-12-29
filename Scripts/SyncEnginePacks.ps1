<#
.SYNOPSIS
    Syncs stock UE 5.9 StarterContent and Mannequins assets into SecondLook_UE5/Content
    from local UE_5.9_Src so GitHub stays fast and pack-free.
#>
param(
    [string]$UeRoot = "I:\Tools\UE_5.9_Src",
    [string]$ProjectRoot = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = "Stop"

$Copies = @(
    @{
        Name = "StarterContent"
        Src  = Join-Path $UeRoot "Samples\StarterContent\Content\StarterContent"
        Dst  = Join-Path $ProjectRoot "Content\StarterContent"
    },
    @{
        Name = "Mannequins"
        Src  = Join-Path $UeRoot "Templates\TemplateResources\High\Characters\Content\Mannequins"
        Dst  = Join-Path $ProjectRoot "Content\Characters\Mannequins"
    }
)

foreach ($Item in $Copies) {
    if (-not (Test-Path $Item.Src)) {
        throw "Missing UE 5.9 source pack: $($Item.Src)"
    }
    New-Item -ItemType Directory -Force -Path $Item.Dst | Out-Null
    Write-Host "Syncing $($Item.Name): $($Item.Src) -> $($Item.Dst)"
    robocopy $Item.Src $Item.Dst /E /XO /NFL /NDL /NJH /NJS /NC /NS | Out-Null
    if ($LASTEXITCODE -ge 8) {
        throw "Robocopy failed for $($Item.Name) with exit code $LASTEXITCODE"
    }
}

Write-Host "UE 5.9 packs synced cleanly into $ProjectRoot\Content."
