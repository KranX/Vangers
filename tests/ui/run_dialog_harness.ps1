# Captures the live escave dialog and the in-game AI/world message (TEST-13
# baseline for UI-14). The scenario loads the real escave fixture save; the
# game-side VANGERS_UI_TEST_DIALOG hook advances to the first question menu,
# dumps the native answer panel/qMenu plus the 800x600 BMP/raw frame, selects
# an answer, asks it, advances the phrase, closes the escave through the normal
# SD_EXIT path and then captures a deterministic incoming world message.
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
if ($Out -eq '') { $Out = Join-Path $root 'build\ui-dialog-test' }

$scripts = Join-Path $Bin 'scripts'
$scriptsBackup = Join-Path $Bin 'scripts-js-backup'
$savegame = Join-Path $Bin 'savegame'
$saveBackup = Join-Path $Bin 'savegame-backup'
$settings = Join-Path $Bin 'settings.toml'
$settingsBackup = Join-Path $Bin 'settings-backup.toml'
$scenario = Join-Path $PSScriptRoot 'escave_pause_scenario.txt'
$goldenDir = Join-Path $PSScriptRoot 'golden'
$sourceSavegame = Join-Path $root 'tests\fixtures\escave_pause\savegame'

if (-not (Test-Path $Exe)) { throw "game executable not found: $Exe" }
if (-not (Test-Path $Bin)) { throw "runtime directory not found: $Bin" }
if (-not (Test-Path $sourceSavegame)) { throw "escave save fixture not found: $sourceSavegame" }
if (-not (Test-Path (Join-Path $sourceSavegame 'save00.dat'))) {
    throw "escave save fixture is missing save00.dat"
}
if (Test-Path $scriptsBackup) { throw "stale scripts backup exists: $scriptsBackup" }
if (Test-Path $saveBackup) { throw "stale savegame backup exists: $saveBackup" }
if (Test-Path $settingsBackup) { throw "stale settings backup exists: $settingsBackup" }

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null
$Out = [System.IO.Path]::GetFullPath($Out)
$Exe = [System.IO.Path]::GetFullPath($Exe)
$Bin = [System.IO.Path]::GetFullPath($Bin)
$fixtureSavegame = Join-Path $Out 'fixture-savegame'
New-Item -ItemType Directory -Path $fixtureSavegame | Out-Null
Copy-Item -Path (Join-Path $sourceSavegame '*') -Destination $fixtureSavegame -Recurse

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

function Compare-BmpGolden([string]$outDir, [string]$name) {
    Add-Type -AssemblyName System.Drawing
    $actualBmp = Join-Path $outDir "$name.bmp"
    if (-not (Test-Path $actualBmp)) { throw "$name screenshot is missing" }

    $image = [System.Drawing.Image]::FromFile($actualBmp)
    try {
        if ($image.Width -ne 800 -or $image.Height -ne 600) {
            throw "$name is $($image.Width)x$($image.Height), expected 800x600"
        }
    } finally {
        $image.Dispose()
    }

    $goldenPng = Join-Path $goldenDir "$name.png"
    if ($UpdateGolden) {
        $image = [System.Drawing.Image]::FromFile($actualBmp)
        try {
            $image.Save($goldenPng, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $image.Dispose()
        }
        return
    }
    if (-not (Test-Path $goldenPng)) {
        throw "golden image missing: $goldenPng (run with -UpdateGolden)"
    }
    $actualBytes = Get-BitmapBytes $actualBmp
    $goldenBytes = Get-BitmapBytes $goldenPng
    if ($actualBytes.Length -ne $goldenBytes.Length) {
        throw "$name screenshot size differs from golden"
    }
    $actualHash = [System.Security.Cryptography.SHA256]::Create().ComputeHash($actualBytes)
    $goldenHash = [System.Security.Cryptography.SHA256]::Create().ComputeHash($goldenBytes)
    if ([System.BitConverter]::ToString($actualHash) -ne [System.BitConverter]::ToString($goldenHash)) {
        throw "$name screenshot differs from golden"
    }
}

function Compare-DumpGolden([string]$outDir, [string]$name) {
    $actual = Join-Path $outDir "$name.txt"
    if (-not (Test-Path $actual)) { throw "$name dump is missing" }
    $golden = Join-Path $goldenDir "$name.txt"
    if ($UpdateGolden) {
        Copy-Item -LiteralPath $actual -Destination $golden -Force
        return
    }
    if (-not (Test-Path $golden)) {
        throw "golden dump missing: $golden (run with -UpdateGolden)"
    }
    $actualBytes = [System.IO.File]::ReadAllBytes($actual)
    $goldenBytes = [System.IO.File]::ReadAllBytes($golden)
    if ($actualBytes.Length -ne $goldenBytes.Length) {
        throw "$name dump size differs from golden"
    }
    for ($i = 0; $i -lt $actualBytes.Length; $i++) {
        if ($actualBytes[$i] -ne $goldenBytes[$i]) {
            throw "$name dump differs from golden at byte $i"
        }
    }
}

function Compare-RawGolden([string]$outDir, [string]$name) {
    $actual = Join-Path $outDir "$name.raw"
    if (-not (Test-Path $actual)) { throw "$name raw screenshot is missing" }
    $golden = Join-Path $goldenDir "$name.raw"
    if ($UpdateGolden) {
        Copy-Item -LiteralPath $actual -Destination $golden -Force
        return
    }
    if (-not (Test-Path $golden)) {
        throw "golden raw screenshot missing: $golden (run with -UpdateGolden)"
    }
    $actualBytes = [System.IO.File]::ReadAllBytes($actual)
    $goldenBytes = [System.IO.File]::ReadAllBytes($golden)
    if ($actualBytes.Length -ne $goldenBytes.Length) {
        throw "$name raw screenshot size differs from golden"
    }
    for ($i = 0; $i -lt $actualBytes.Length; $i++) {
        if ($actualBytes[$i] -ne $goldenBytes[$i]) {
            throw "$name raw screenshot differs from golden at byte $i"
        }
    }
}

if (Test-Path $scripts) { Rename-Item -LiteralPath $scripts -NewName 'scripts-js-backup' }
New-Item -ItemType Junction -Path $scripts -Target (Join-Path $root 'scripts') | Out-Null
if (Test-Path $savegame) { Rename-Item -LiteralPath $savegame -NewName 'savegame-backup' }
New-Item -ItemType Junction -Path $savegame -Target $fixtureSavegame | Out-Null

$hadSettings = Test-Path $settings
if ($hadSettings) { Move-Item -LiteralPath $settings -Destination $settingsBackup }
$fixtureSettings = @'
format_version = 1

[video]
ttf_text = false
fullscreen = false
resolution = "800x600"
fps = 20
detail = 0
keep_terrain_changes = false
destroy_terrain = true

[audio]
sound_enabled = true
sound_volume = 13
music_enabled = true
music_volume = 26
panning = true
engine_noise = false
background_sound = true

[gameplay]
tutorial = true
auto_acceleration = true
camera_rotation = false
camera_slope = false
camera_zoom = false

[network]
player_name = "Vanger"
player_color = 0
player_password = "SOME UNIQUE STRING"
'@
[System.IO.File]::WriteAllText($settings, $fixtureSettings, [System.Text.Encoding]::ASCII)

function Invoke-DialogRun([string]$runOut) {
    if (-not (Test-Path $runOut)) {
        New-Item -ItemType Directory -Path $runOut | Out-Null
    }
    [System.IO.File]::WriteAllText($settings, $fixtureSettings, [System.Text.Encoding]::ASCII)
    Remove-Item -LiteralPath $fixtureSavegame -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Path $fixtureSavegame | Out-Null
    Copy-Item -Path (Join-Path $sourceSavegame '*') -Destination $fixtureSavegame -Recurse
    $env:VANGERS_UI_TEST_OUT = $runOut
    $env:VANGERS_UI_TEST_DIALOG = '1'
    $env:VANGERS_UI_TEST_DIALOG_ACTIONS = '1'
    $env:VANGERS_UI_TEST_DIALOG_EXIT = 'close'
    $env:VANGERS_UI_TEST_DIALOG_WORLD = '1'
    $env:VANGERS_UI_TEST_KEEP_RUNNING = '1'
    $stdout = Join-Path $runOut 'stdout.log'
    $stderr = Join-Path $runOut 'stderr.log'
    $arguments = @(
        '-skipintro', '--scripting=on', '--ui-renderer=on', "--ui-test=$scenario"
    )
    $process = Start-Process -FilePath $Exe `
        -WorkingDirectory $Bin `
        -WindowStyle Hidden `
        -ArgumentList $arguments `
        -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    if (-not $process.WaitForExit(120000)) {
        Stop-Process -Id $process.Id -Force
        throw 'dialog run timed out'
    }
    $errors = Get-Content $stderr -ErrorAction SilentlyContinue
    if ($errors -match 'dialog snapshot:' -or $errors -match 'world message snapshot:' -or
        $errors -match 'dialog layout disabled' -or $errors -match 'world message layout disabled') {
        $errors | Select-Object -Last 20
        throw 'dialog run failed'
    }
    foreach ($prefix in @('dialog', 'dialog_actions', 'dialog_advance', 'world_message')) {
        Compare-BmpGolden $runOut $prefix
        Compare-DumpGolden $runOut $prefix
        Compare-RawGolden $runOut $prefix
    }

    $marker = Join-Path $runOut 'dialog_exit.txt'
    if (-not (Test-Path $marker)) {
        throw 'dialog close marker is missing'
    }
    $markerText = Get-Content $marker -Raw
    if ($markerText -notmatch 'exit=close') {
        throw "dialog close marker has unexpected content: $markerText"
    }
}

try {
    # Keep the SDL window unmapped and disable the real audio device; the
    # screenshots read the software buffers directly.
    $env:VANGERS_TEST_HEADLESS = '1'
    $env:SDL_AUDIODRIVER = 'dummy'
    $env:PATH = "$Bin;C:\msys64\ucrt64\bin;$env:PATH"
    Invoke-DialogRun (Join-Path $Out 'run')
    Write-Host 'dialog snapshot passed'
} finally {
    Remove-Item Env:\VANGERS_UI_TEST_OUT -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_TEST_HEADLESS -ErrorAction SilentlyContinue
    Remove-Item Env:\SDL_AUDIODRIVER -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_DIALOG -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_DIALOG_ACTIONS -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_DIALOG_EXIT -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_DIALOG_WORLD -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_KEEP_RUNNING -ErrorAction SilentlyContinue
    if (Test-Path $scripts) { (Get-Item $scripts).Delete() }
    if (Test-Path $scriptsBackup) { Rename-Item $scriptsBackup -NewName 'scripts' }
    if (Test-Path $savegame) { (Get-Item $savegame).Delete() }
    if (Test-Path $saveBackup) { Rename-Item $saveBackup -NewName 'savegame' }
    if (Test-Path $settings) { Remove-Item -LiteralPath $settings -Force }
    if ($hadSettings -and (Test-Path $settingsBackup)) {
        Move-Item -LiteralPath $settingsBackup -Destination $settings
    }
}
