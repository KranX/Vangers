# Runs the deterministic live UI harness (TEST-13) against a built game.
# Requires the runtime resource directory (vangers/bin) and the project scripts.
param(
    [string]$Exe = '',
    [string]$Bin = '',
    [string]$Out = '',
    [switch]$UpdateGolden
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Exe -eq '') { $Exe = Join-Path $root 'build\src\vangers.exe' }
if ($Bin -eq '') { $Bin = Join-Path $root 'vangers\bin' }
if ($Out -eq '') { $Out = Join-Path $root 'build\ui-test' }

$scripts = Join-Path $Bin 'scripts'
$backup = Join-Path $Bin 'scripts-js-backup'
$scenario = Join-Path $PSScriptRoot 'menu_scenario.txt'

if (-not (Test-Path $Exe)) { throw "game executable not found: $Exe" }
if (-not (Test-Path $Bin)) { throw "runtime directory not found: $Bin" }
if (-not (Test-Path $scenario)) { throw "scenario not found: $scenario" }
if (Test-Path $backup) { throw "stale scripts backup exists: $backup" }

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null

if (Test-Path $scripts) { Rename-Item -LiteralPath $scripts -NewName 'scripts-js-backup' }
New-Item -ItemType Junction -Path $scripts -Target (Join-Path $root 'scripts') | Out-Null

try {
    $env:VANGERS_UI_TEST_OUT = $Out
    $env:PATH = "$Bin;C:\msys64\ucrt64\bin;$env:PATH"
    $stdout = Join-Path $Out 'stdout.log'
    $stderr = Join-Path $Out 'stderr.log'
    $process = Start-Process -FilePath $Exe `
        -WorkingDirectory $Bin `
        -ArgumentList '-skipintro', '--scripting=on', '--ui-renderer=on', "--ui-test=$scenario" `
        -PassThru -Wait -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    if ($process.ExitCode -ne 0) {
        Get-Content $stderr -ErrorAction SilentlyContinue | Select-Object -Last 20
        throw "UI harness exited with code $($process.ExitCode)"
    }
} finally {
    Remove-Item Env:\VANGERS_UI_TEST_OUT -ErrorAction SilentlyContinue
    if (Test-Path $scripts) { & cmd.exe /c rmdir "$scripts" }
    if (Test-Path $backup) { Rename-Item -LiteralPath $backup -NewName 'scripts' }
}

$required = @(
    'main_menu.bmp', 'main_menu.txt', 'main_menu_focus.txt',
    'options.bmp', 'options.txt', 'load_menu.bmp', 'load_menu.txt'
)
$missing = @()
foreach ($name in $required) {
    if (-not (Test-Path (Join-Path $Out $name))) { $missing += $name }
}
if ($missing.Count -gt 0) {
    throw "UI harness did not produce: $($missing -join ', ')"
}

$mainDump = Get-Content (Join-Path $Out 'main_menu.txt') -Raw
$focusDump = Get-Content (Join-Path $Out 'main_menu_focus.txt') -Raw
$optionsDump = Get-Content (Join-Path $Out 'options.txt') -Raw
$loadDump = Get-Content (Join-Path $Out 'load_menu.txt') -Raw

if (-not $mainDump.Contains('screen=main_menu')) { throw 'main menu dump is missing its screen' }
if (-not $mainDump.Contains('NEW GAME')) { throw 'main menu dump is missing the new-game label' }
if (-not $focusDump.Contains('focus=load_game')) { throw 'focus did not move to load_game' }
if (-not $optionsDump.Contains('screen=options')) { throw 'options dump is missing its screen' }
if (-not $optionsDump.Contains('GRAPHICS')) { throw 'options dump is missing the graphics label' }
if (-not $loadDump.Contains('screen=load_menu')) { throw 'load menu dump is missing its screen' }

Add-Type -AssemblyName System.Drawing
foreach ($name in @('main_menu.bmp', 'options.bmp', 'load_menu.bmp')) {
    $path = Join-Path $Out $name
    $image = [System.Drawing.Image]::FromFile($path)
    try {
        if ($image.Width -ne 800 -or $image.Height -ne 600) {
            throw "$name is $($image.Width)x$($image.Height), expected 800x600"
        }
    } finally {
        $image.Dispose()
    }
}

function Get-BitmapBytes([string]$path) {
    $bitmap = New-Object System.Drawing.Bitmap($path)
    try {
        $rect = New-Object System.Drawing.Rectangle(0, 0, $bitmap.Width, $bitmap.Height)
        $data = $bitmap.LockBits(
            $rect,
            [System.Drawing.Imaging.ImageLockMode]::ReadOnly,
            [System.Drawing.Imaging.PixelFormat]::Format32bppArgb
        )
        try {
            $bytes = New-Object byte[] ($data.Stride * $data.Height)
            [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)
            return ,$bytes
        } finally {
            $bitmap.UnlockBits($data)
        }
    } finally {
        $bitmap.Dispose()
    }
}

$goldenDir = Join-Path $PSScriptRoot 'golden'
foreach ($name in @('main_menu', 'options')) {
    $actual = Join-Path $Out "$name.bmp"
    $golden = Join-Path $goldenDir "$name.png"
    if ($UpdateGolden) {
        $image = [System.Drawing.Image]::FromFile($actual)
        try {
            $image.Save($golden, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $image.Dispose()
        }
        continue
    }
    if (-not (Test-Path $golden)) {
        throw "golden image missing: $golden (run with -UpdateGolden)"
    }
    $actualBytes = Get-BitmapBytes $actual
    $goldenBytes = Get-BitmapBytes $golden
    if ($actualBytes.Length -ne $goldenBytes.Length) {
        throw "$name screenshot size differs from golden"
    }
    $differences = 0
    for ($i = 0; $i -lt $actualBytes.Length; ++$i) {
        if ($actualBytes[$i] -ne $goldenBytes[$i]) {
            ++$differences
        }
    }
    if ($differences -ne 0) {
        throw "$name differs from golden ($differences byte differences)"
    }
}

Write-Output "UI harness artifacts: $Out"
Get-ChildItem $Out | Select-Object Name, Length
