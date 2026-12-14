# Verifies that the game setup menu appends registered mod modes instead of
# replacing a base mode. The mod is copied into the runtime scripts directory
# for the duration of the test and removed afterwards when it was not present.
param(
    [string]$Exe = '',
    [string]$Bin = '',
    [string]$Out = ''
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Exe -eq '') { $Exe = Join-Path $root 'build\src\vangers.exe' }
if ($Bin -eq '') { $Bin = Join-Path $root 'vangers\bin' }
if ($Out -eq '') { $Out = Join-Path $root 'build\ui-mod-mode-test' }

$source = Join-Path $root 'scripts\mods\control_point'
$target = Join-Path $Bin 'scripts\mods\control_point'
$goldenPng = Join-Path $PSScriptRoot 'golden\page\select_game_mod_menu.png'
$goldenTxt = Join-Path $PSScriptRoot 'golden\page\select_game_mod_menu.txt'
$name = 'select_game_mod_menu'

if (-not (Test-Path $source)) { throw "control_point mod source not found: $source" }
if (-not (Test-Path $Exe)) { throw "game executable not found: $Exe" }
if (-not (Test-Path $Bin)) { throw "runtime directory not found: $Bin" }
if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null

$createdMod = $false
if (-not (Test-Path $target)) {
    Copy-Item -LiteralPath $source -Destination $target -Recurse
    $createdMod = $true
}

try {
    $scenario = Join-Path $Out 'scenario.txt'
    @"
wait 2
dump `${OUT}/$name.txt
screenshot `${OUT}/$name.bmp
quit
"@ | Set-Content -LiteralPath $scenario -Encoding ascii

    & (Join-Path $PSScriptRoot 'run_page_harness.ps1') `
        -Exe $Exe `
        -Bin $Bin `
        -Out (Join-Path $Out 'page') `
        -Page 'Select Game' `
        -Scenario $scenario `
        -Name $name `
        -IncludeModRows `
        -UpdateGolden:$true | Out-Null

    $dump = Get-Content -LiteralPath (Join-Path $Out "page\$name.txt") -Raw
    if ($dump -notmatch 'mod_mode_control_point:control_point') {
        throw 'mod mode row is missing from the Select Game page'
    }
    if ($dump -notmatch ',Control Point,select_mode:control_point:control_point,') {
        throw 'mod mode row does not show the content title/action'
    }
    Write-Output 'control_point:control_point menu row is present'
} finally {
    Remove-Item -LiteralPath $goldenPng -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $goldenTxt -Force -ErrorAction SilentlyContinue
    if ($createdMod) {
        Remove-Item -LiteralPath $target -Recurse -Force -ErrorAction SilentlyContinue
    }
}
