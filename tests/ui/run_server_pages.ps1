# Runs the live page harness over the native server-flow pages that do not
# require a live network game. Each page gets its own scenario, dump and 800x600
# BMP golden under tests/ui/golden/page.
param(
    [string]$Exe = '',
    [string]$Bin = '',
    [string]$Out = '',
    [switch]$Russian,
    [switch]$UpdateGolden
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Exe -eq '') { $Exe = Join-Path $root 'build\src\vangers.exe' }
if ($Bin -eq '') { $Bin = Join-Path $root 'vangers\bin' }
if ($Out -eq '') { $Out = Join-Path $root 'build\ui-server-pages-test' }

$pages = @(
    @{ Page = 'Server screen'; Name = 'server' },
    @{ Page = 'Search server screen'; Name = 'server_search' },
    @{ Page = 'iSearch server screen'; Name = 'server_isearch' },
    @{ Page = 'Searching screen'; Name = 'server_searching' },
    @{ Page = 'Configuration screen'; Name = 'server_player' },
    @{ Page = 'Configuration screen 2'; Name = 'server_player2' },
    @{ Page = 'Failed screen'; Name = 'server_failed' },
    @{ Page = 'Config Failed screen'; Name = 'server_config_failed' },
    @{ Page = 'Game Params 0'; Name = 'server_game_params' },
    @{ Page = 'Game Params 1'; Name = 'server_game_params1' },
    @{ Page = 'Game Params 2'; Name = 'server_game_params2' },
    @{ Page = 'Game Params 3'; Name = 'server_game_params3' },
    @{ Page = 'Game Params 4'; Name = 'server_game_params4' },
    @{ Page = 'Server Info screen'; Name = 'server_info' },
    @{ Page = 'Chat screen'; Name = 'server_chat' },
    @{ Page = 'Create server screen'; Name = 'server_create' },
    @{ Page = 'Server Config screen'; Name = 'server_register' },
    @{ Page = 'Select Game'; Name = 'server_select_game' },
    @{ Page = 'HallOfFame screen'; Name = 'server_hall_of_fame' },
    @{ Page = 'INet Host screen'; Name = 'server_host' },
    @{ Page = 'Port screen'; Name = 'server_port' }
)

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null

foreach ($entry in $pages) {
    $name = $entry.Name
    $golden = if ($Russian) { "${name}_ru" } else { $name }
    $scenario = Join-Path $Out "$name.scenario.txt"
    @"
wait 2
dump `${OUT}/$golden.txt
screenshot `${OUT}/$golden.bmp
quit
"@ | Set-Content -LiteralPath $scenario -Encoding ascii
    $extra = @{}
    if ($Russian) {
        $extra.ExtraArgs = @('-russian')
    }
    Write-Output "page $($entry.Page) -> $golden"
    & (Join-Path $PSScriptRoot 'run_page_harness.ps1') `
        -Exe $Exe `
        -Bin $Bin `
        -Out (Join-Path $Out "$name$(if ($Russian) { '-ru' })") `
        -Page $entry.Page `
        -Scenario $scenario `
        -Name $golden `
        @extra `
        -UpdateGolden:$UpdateGolden
}

Write-Output "server page harness artifacts: $Out"
