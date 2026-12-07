# Runs the deterministic live UI harness (TEST-13) against a built game.
# Requires the runtime resource directory (vangers/bin) and the project scripts.
param(
    [string]$Exe = '',
    [string]$Bin = '',
    [string]$Out = '',
    [ValidateSet('en', 'ru', 'both')]
    [string]$Language = 'both',
    [switch]$UpdateGolden
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Exe -eq '') { $Exe = Join-Path $root 'build\src\vangers.exe' }
if ($Bin -eq '') { $Bin = Join-Path $root 'vangers\bin' }
if ($Out -eq '') { $Out = Join-Path $root 'build\ui-test' }

$scripts = Join-Path $Bin 'scripts'
$backup = Join-Path $Bin 'scripts-js-backup'
$savegame = Join-Path $Bin 'savegame'
$saveBackup = Join-Path $Bin 'savegame-backup'
$settings = Join-Path $Bin 'settings.toml'
$settingsBackup = Join-Path $Bin 'settings-backup.toml'
$scenario = Join-Path $PSScriptRoot 'menu_scenario.txt'
$goldenDir = Join-Path $PSScriptRoot 'golden'

$modes = @('en', 'ru')
if ($Language -ne 'both') { $modes = @($Language) }

if (-not (Test-Path $Exe)) { throw "game executable not found: $Exe" }
if (-not (Test-Path $Bin)) { throw "runtime directory not found: $Bin" }
if (-not (Test-Path $scenario)) { throw "scenario not found: $scenario" }
if (Test-Path $backup) { throw "stale scripts backup exists: $backup" }
if (Test-Path $saveBackup) { throw "stale savegame backup exists: $saveBackup" }
if (Test-Path $settingsBackup) { throw "stale settings backup exists: $settingsBackup" }

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null
$fixtureSavegame = Join-Path $Out 'fixture-savegame'
New-Item -ItemType Directory -Path $fixtureSavegame | Out-Null

function Write-FixtureSave([string]$path, [byte[]]$name, [byte[]]$time) {
    $header = [int]$name.Length -bor ([int]$time.Length -shl 16)
    $bytes = New-Object byte[] (4 + $name.Length + $time.Length)
    [System.BitConverter]::GetBytes($header).CopyTo($bytes, 0)
    $name.CopyTo($bytes, 4)
    $time.CopyTo($bytes, 4 + $name.Length)
    [System.IO.File]::WriteAllBytes($path, $bytes)
}

$ascii = [System.Text.Encoding]::ASCII
Write-FixtureSave (Join-Path $fixtureSavegame 'save00.dat') `
    $ascii.GetBytes('FIXTURE ONE') $ascii.GetBytes('1:02:03:04')
Write-FixtureSave (Join-Path $fixtureSavegame 'save03.dat') `
    ([byte[]](0x92, 0x85, 0x91, 0x92)) $ascii.GetBytes('2:03:04:05')
Write-FixtureSave (Join-Path $fixtureSavegame 'save07.dat') `
    $ascii.GetBytes('AUTOSAVE') $ascii.GetBytes('3:04:05:06')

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

function Get-BytesHash([byte[]]$bytes) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $hash = $sha.ComputeHash($bytes)
        return ($hash | ForEach-Object { $_.ToString('x2') }) -join ''
    } finally {
        $sha.Dispose()
    }
}

function Test-ContainsBytes([byte[]]$haystack, [byte[]]$needle) {
    for ($i = 0; $i -le $haystack.Length - $needle.Length; ++$i) {
        $match = $true
        for ($j = 0; $j -lt $needle.Length; ++$j) {
            if ($haystack[$i + $j] -ne $needle[$j]) {
                $match = $false
                break
            }
        }
        if ($match) { return $true }
    }
    return $false
}

function Test-ContainsAscii([byte[]]$haystack, [string]$text) {
    $needle = [System.Text.Encoding]::ASCII.GetBytes($text)
    return Test-ContainsBytes $haystack $needle
}

function Test-ModeArtifacts([string]$mode, [string]$modeOut) {
    $required = @(
        'main_menu.bmp', 'main_menu.txt', 'main_menu_focus.txt',
        'main_menu_hover.txt', 'options.bmp', 'options.txt',
        'graphics.bmp', 'graphics.txt', 'graphics_toggle.txt',
        'graphics_restore.txt', 'sound.bmp', 'sound.txt', 'sound_toggle.txt',
        'sound_restore.txt', 'sound_rclick.txt', 'sound_rclick_restore.txt',
        'sound_volume.bmp', 'sound_volume.txt', 'load_menu.bmp', 'load_menu.txt'
    )
    $missing = @()
    foreach ($name in $required) {
        if (-not (Test-Path (Join-Path $modeOut $name))) { $missing += $name }
    }
    if ($missing.Count -gt 0) {
        throw "UI harness ($mode) did not produce: $($missing -join ', ')"
    }

    $main = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu.txt'))
    $focus = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_focus.txt'))
    $hover = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_hover.txt'))
    $options = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'options.txt'))
    $graphics = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'graphics.txt'))
    $graphicsToggle =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'graphics_toggle.txt'))
    $graphicsRestore =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'graphics_restore.txt'))
    $sound = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'sound.txt'))
    $soundToggle =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'sound_toggle.txt'))
    $soundRestore =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'sound_restore.txt'))
    $soundRClick =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'sound_rclick.txt'))
    $soundRClickRestore =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'sound_rclick_restore.txt'))
    $soundVolume =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'sound_volume.txt'))
    $load = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'load_menu.txt'))

    if (-not (Test-ContainsAscii $main 'screen=main_menu')) {
        throw "main menu dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $main 'NEW GAME')) {
        if ($mode -eq 'en') {
            throw 'main menu dump is missing the new-game label'
        }
    }
    if ($mode -eq 'ru') {
        # CP866 bytes for "НОВАЯ ИГРА".
        $novayaIgra = [byte[]](0x8D, 0x8E, 0x82, 0x80, 0x9F, 0x20, 0x88, 0x83, 0x90, 0x80)
        if (-not (Test-ContainsBytes $main $novayaIgra)) {
            throw 'Russian main menu dump is missing the new-game label'
        }
    }
    if (-not (Test-ContainsAscii $focus 'focus=load_game')) {
        throw "focus did not move to load_game ($mode)"
    }
    if (-not (Test-ContainsAscii $focus 'scale=-255')) {
        throw "focus animation ($mode) did not lower the old item"
    }
    if (-not (Test-ContainsAscii $focus 'scale=256')) {
        throw "focus animation ($mode) did not raise the new item"
    }
    if (-not (Test-ContainsAscii $hover 'focus=load_game')) {
        throw "hover did not focus load_game ($mode)"
    }
    if (-not (Test-ContainsAscii $options 'screen=options')) {
        throw "options dump ($mode) is missing its screen"
    }
    if ($mode -eq 'en') {
        if (-not (Test-ContainsAscii $options 'GRAPHICS')) {
            throw 'options dump is missing the graphics label'
        }
    } else {
        # CP866 bytes for "ГРАФИКА".
        $grafika = [byte[]](0x83, 0x90, 0x80, 0x94, 0x88, 0x8A, 0x80)
        if (-not (Test-ContainsBytes $options $grafika)) {
            throw 'Russian options dump is missing the graphics label'
        }
    }
    if (-not (Test-ContainsAscii $graphics 'screen=graphics')) {
        throw "graphics dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $graphics 'toggle_tutorial')) {
        throw "graphics dump ($mode) is missing the tutorial toggle"
    }
    if ((Get-BytesHash $graphics) -eq (Get-BytesHash $graphicsToggle)) {
        throw "graphics tutorial toggle ($mode) did not change the label"
    }
    if ((Get-BytesHash $graphics) -ne (Get-BytesHash $graphicsRestore)) {
        throw "graphics tutorial toggle ($mode) did not restore its state"
    }
    if (-not (Test-ContainsAscii $sound 'screen=sound')) {
        throw "sound dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $sound 'value=13,max=26')) {
        throw "sound dump ($mode) ignored the fixture volume"
    }
    if (-not (Test-ContainsAscii $sound 'widget=engine_noise_label')) {
        throw "sound dump ($mode) is missing the engine-noise label"
    }
    if ((Get-BytesHash $sound) -eq (Get-BytesHash $soundToggle)) {
        throw "sound effects toggle ($mode) did not change the label"
    }
    if ((Get-BytesHash $sound) -ne (Get-BytesHash $soundRestore)) {
        throw "sound effects toggle ($mode) did not restore its state"
    }
    if ((Get-BytesHash $sound) -eq (Get-BytesHash $soundRClick)) {
        throw "right click ($mode) did not toggle the music label"
    }
    if ((Get-BytesHash $sound) -ne (Get-BytesHash $soundRClickRestore)) {
        throw "right click ($mode) did not restore its state"
    }
    if (-not (Test-ContainsAscii $soundVolume 'value=11,max=26')) {
        throw "sound volume slider ($mode) did not move to the clicked value"
    }
    if (-not (Test-ContainsAscii $load 'screen=load_menu')) {
        throw "load menu dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $load 'slot=0,1,FIXTURE ONE')) {
        throw "load menu dump ($mode) is missing the first fixture save"
    }
    if (-not (Test-ContainsAscii $load 'slot=7,1,AUTOSAVE')) {
        throw "load menu dump ($mode) is missing the third fixture save"
    }
    if ($mode -eq 'en') {
        if (-not (Test-ContainsAscii $load 'slot=8,0,Empty slot')) {
            throw 'English load menu dump is missing the empty-slot label'
        }
    } else {
        # CP866 bytes for "ТЕСТ" and "Пустой слот".
        $testName = [byte[]](0x92, 0x85, 0x91, 0x92)
        if (-not (Test-ContainsBytes $load $testName)) {
            throw 'Russian load menu dump is missing the fixture save name'
        }
        $emptySlot = [byte[]](
            0x8F, 0xE3, 0xE1, 0xE2, 0xAE, 0xA9, 0x20,
            0xE1, 0xAB, 0xAE, 0xE2
        )
        if (-not (Test-ContainsBytes $load $emptySlot)) {
            throw 'Russian load menu dump is missing the empty-slot label'
        }
    }

    Add-Type -AssemblyName System.Drawing
    foreach ($name in @(
        'main_menu.bmp', 'options.bmp', 'graphics.bmp', 'sound.bmp',
        'sound_volume.bmp', 'load_menu.bmp'
    )) {
        $path = Join-Path $modeOut $name
        $image = [System.Drawing.Image]::FromFile($path)
        try {
            if ($image.Width -ne 800 -or $image.Height -ne 600) {
                throw "$name ($mode) is $($image.Width)x$($image.Height), expected 800x600"
            }
        } finally {
            $image.Dispose()
        }
    }
}

function Compare-Golden([string]$mode, [string]$modeOut, [string]$name) {
    $actual = Join-Path $modeOut "$name.bmp"
    $suffix = if ($mode -eq 'en') { '' } else { '_ru' }
    $golden = Join-Path $goldenDir "$name$suffix.png"
    if ($UpdateGolden) {
        $image = [System.Drawing.Image]::FromFile($actual)
        try {
            $image.Save($golden, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $image.Dispose()
        }
        return
    }
    if (-not (Test-Path $golden)) {
        throw "golden image missing: $golden (run with -UpdateGolden)"
    }
    $actualBytes = Get-BitmapBytes $actual
    $goldenBytes = Get-BitmapBytes $golden
    if ($actualBytes.Length -ne $goldenBytes.Length) {
        throw "$name ($mode) screenshot size differs from golden"
    }
    $actualHash = Get-BytesHash $actualBytes
    $goldenHash = Get-BytesHash $goldenBytes
    if ($actualHash -ne $goldenHash) {
        throw "$name ($mode) differs from golden ($actualHash != $goldenHash)"
    }
}

if (Test-Path $scripts) { Rename-Item -LiteralPath $scripts -NewName 'scripts-js-backup' }
New-Item -ItemType Junction -Path $scripts -Target (Join-Path $root 'scripts') | Out-Null
if (Test-Path $savegame) { Rename-Item -LiteralPath $savegame -NewName 'savegame-backup' }
New-Item -ItemType Junction -Path $savegame -Target $fixtureSavegame | Out-Null

# Deterministic options for screenshots: a half sound bar, full music bar and
# one toggle off exercise both slider states and both ON/OFF labels.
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

try {
    foreach ($mode in $modes) {
        $modeOut = Join-Path $Out $mode
        New-Item -ItemType Directory -Path $modeOut | Out-Null
        $env:VANGERS_UI_TEST_OUT = $modeOut
        $env:PATH = "$Bin;C:\msys64\ucrt64\bin;$env:PATH"
        $arguments = @(
            '-skipintro', '--scripting=on', '--ui-renderer=on', "--ui-test=$scenario"
        )
        if ($mode -eq 'ru') { $arguments = @('-russian') + $arguments }
        $stdout = Join-Path $modeOut 'stdout.log'
        $stderr = Join-Path $modeOut 'stderr.log'
        $process = Start-Process -FilePath $Exe `
            -WorkingDirectory $Bin `
            -ArgumentList $arguments `
            -PassThru -Wait -RedirectStandardOutput $stdout -RedirectStandardError $stderr
        if ($process.ExitCode -ne 0) {
            Get-Content $stderr -ErrorAction SilentlyContinue | Select-Object -Last 20
            throw "UI harness ($mode) exited with code $($process.ExitCode)"
        }
        Test-ModeArtifacts $mode $modeOut
    }
} finally {
    Remove-Item Env:\VANGERS_UI_TEST_OUT -ErrorAction SilentlyContinue
    if (Test-Path $scripts) { & cmd.exe /c rmdir "$scripts" }
    if (Test-Path $backup) { Rename-Item -LiteralPath $backup -NewName 'scripts' }
    if (Test-Path $savegame) { & cmd.exe /c rmdir "$savegame" }
    if (Test-Path $saveBackup) { Rename-Item -LiteralPath $saveBackup -NewName 'savegame' }
    if (Test-Path $settings) { Remove-Item -LiteralPath $settings -Force }
    if ($hadSettings -and (Test-Path $settingsBackup)) {
        Move-Item -LiteralPath $settingsBackup -Destination $settings
    }
}

foreach ($mode in $modes) {
    $modeOut = Join-Path $Out $mode
    foreach ($name in @(
        'main_menu', 'options', 'graphics', 'sound', 'sound_volume',
        'load_menu'
    )) {
        Compare-Golden $mode $modeOut $name
    }
}

Write-Output "UI harness artifacts: $Out"
Get-ChildItem $Out -Recurse -File | Select-Object FullName, Length
