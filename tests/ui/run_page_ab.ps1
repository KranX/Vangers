# Live A/B check for converted native pages: runs the same page twice through
# the shared harness, once with the layout drawing path and once with
# VANGERS_UI_TEST_NATIVE_PAGE=1 forcing the native draw. Both runs compare
# against the same page golden; this script also compares the two BMP/dump
# outputs directly so a golden updated from the wrong path is caught.
param(
    [string]$Exe = '',
    [string]$Bin = '',
    [string]$Out = ''
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Exe -eq '') { $Exe = Join-Path $root 'build\src\vangers.exe' }
if ($Bin -eq '') { $Bin = Join-Path $root 'vangers\bin' }
if ($Out -eq '') { $Out = Join-Path $root 'build\ui-page-ab-test' }

$pages = @(
    @{ Page = 'Multiplayer screen'; Name = 'lan' },
    @{ Page = 'Identification screen'; Name = 'identification' },
    @{ Page = 'Port screen'; Name = 'server_port' },
    @{ Page = 'Server Config screen'; Name = 'server_register' },
    @{ Page = 'Game Params 0'; Name = 'server_game_params' },
    @{ Page = 'INet Host screen'; Name = 'server_host' },
    @{
        Page = 'INet Host screen'
        Name = 'server_host_proxy'
        Commands = @('click 480 255')
    },
    @{
        Page = 'iSearch server screen'
        Name = 'server_isearch_servers'
        Env = @{ VANGERS_UI_TEST_SERVERS = '1' }
    },
    @{
        Page = 'MultiGame Results screen'
        Name = 'results_chrome'
        Env = @{ VANGERS_UI_TEST_RESULTS = '1' }
    },
    @{
        Page = 'MultiGame Results screen 2'
        Name = 'results_detail'
        Env = @{ VANGERS_UI_TEST_RESULTS = '1' }
    },
    @{
        Page = 'MultiGame Results screen'
        Name = 'results_chrome_ru'
        Args = @('-russian')
        Env = @{ VANGERS_UI_TEST_RESULTS = '1' }
    },
    @{
        Page = 'MultiGame Results screen 2'
        Name = 'results_detail_ru'
        Args = @('-russian')
        Env = @{ VANGERS_UI_TEST_RESULTS = '1' }
    }
)

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null

foreach ($entry in $pages) {
    $name = $entry.Name
    $scenario = Join-Path $Out "$name.scenario.txt"
    $lines = @('wait 2')
    if ($entry.ContainsKey('Commands')) {
        $lines += $entry.Commands
    }
    $lines += @(
        "dump `${OUT}/$name.txt",
        "screenshot `${OUT}/$name.bmp",
        'quit'
    )
    $lines -join "`r`n" | Set-Content -LiteralPath $scenario -Encoding ascii

    foreach ($mode in @('layout', 'native')) {
        $target = Join-Path $Out "$name-$mode"
        if ($mode -eq 'native') {
            $env:VANGERS_UI_TEST_NATIVE_PAGE = '1'
        } else {
            Remove-Item Env:\VANGERS_UI_TEST_NATIVE_PAGE -ErrorAction SilentlyContinue
        }
        $saved_env = @{}
        if ($entry.ContainsKey('Env')) {
            foreach ($key in $entry.Env.Keys) {
                $saved_env[$key] = [System.Environment]::GetEnvironmentVariable($key)
                [System.Environment]::SetEnvironmentVariable($key, $entry.Env[$key])
            }
        }
        $harnessArgs = @{}
        if ($entry.ContainsKey('Args')) {
            $harnessArgs.ExtraArgs = $entry.Args
        }
        try {
            & (Join-Path $PSScriptRoot 'run_page_harness.ps1') `
                -Exe $Exe `
                -Bin $Bin `
                -Out $target `
                -Page $entry.Page `
                -Scenario $scenario `
                -Name $name `
                @harnessArgs
        } finally {
            Remove-Item Env:\VANGERS_UI_TEST_NATIVE_PAGE -ErrorAction SilentlyContinue
            foreach ($key in $saved_env.Keys) {
                [System.Environment]::SetEnvironmentVariable($key, $saved_env[$key])
            }
        }
    }

    $layoutBmp = Join-Path (Join-Path $Out "$name-layout") "$name.bmp"
    $nativeBmp = Join-Path (Join-Path $Out "$name-native") "$name.bmp"
    $layoutDump = Join-Path (Join-Path $Out "$name-layout") "$name.txt"
    $nativeDump = Join-Path (Join-Path $Out "$name-native") "$name.txt"
    $layoutHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $layoutBmp).Hash
    $nativeHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $nativeBmp).Hash
    if ($layoutHash -ne $nativeHash) {
        throw "$name layout/native screenshots differ"
    }
    if ((Get-Content -Raw -LiteralPath $layoutDump) -ne (Get-Content -Raw -LiteralPath $nativeDump)) {
        throw "$name layout/native dumps differ"
    }
    Write-Output "$name layout/native A/B ok"
}

Write-Output "page A/B artifacts: $Out"
