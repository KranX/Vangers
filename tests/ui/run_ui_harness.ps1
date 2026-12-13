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
$probeScenario = Join-Path $PSScriptRoot 'mouse_scaling_scenario.txt'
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
        'main_menu_hover.txt', 'main_menu_hover_word.txt', 'main_menu_select.txt', 'main_menu_bug.txt', 'main_menu_bug_done.txt', 'main_menu_press.txt', 'main_menu_press.bmp', 'main_menu_rclick_rise.txt', 'main_menu_rclick.txt', 'main_menu_rclick_hide.txt', 'main_menu_rclick_gone.txt', 'main_menu_rclick.bmp', 'options_rclick.bmp', 'options.bmp', 'options.txt',
        'graphics.bmp', 'graphics.txt', 'graphics_toggle.txt',
        'graphics_restore.txt', 'sound.bmp', 'sound.txt', 'sound_toggle.txt',
        'sound_restore.txt', 'sound_rclick.txt', 'sound_rclick_restore.txt',
        'sound_volume.bmp', 'sound_volume.txt', 'controls_menu.bmp',
        'controls_menu.txt', 'controls_movement.bmp', 'controls_movement.txt',
        'controls_capture.txt', 'controls_bound.txt', 'controls_deleted.txt',
        'controls_reset.txt', 'controls_utility.bmp', 'controls_utility.txt',
        'controls_combat.txt', 'controls_camera.txt', 'controls_misc.txt',
        'controls_back.txt', 'controls_menu_back.txt',
        'credits.bmp', 'credits.txt', 'credits0.bmp', 'credits0.txt',
        'credits1.bmp', 'credits1.txt', 'credits2.bmp', 'credits2.txt',
        'credits3.bmp', 'credits3.txt', 'credits4.txt', 'credits5.bmp',
        'credits5.txt', 'credits6.bmp', 'credits6.txt', 'credits7.txt',
        'credits8.bmp', 'credits8.txt', 'credits_back.txt',
        'credits6_back.txt',
        'load_menu.bmp', 'load_menu.txt',
        'intro.bmp', 'intro.txt', 'intro_next.bmp', 'intro_next.txt',
        'intro_next2.txt', 'intro_prev.txt', 'intro_genesis.bmp',
        'intro_genesis.txt'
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
    $hoverWord =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_hover_word.txt'))
    $select =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_select.txt'))
    $bug = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_bug.txt'))
    $bugDone =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_bug_done.txt'))
    $rclick =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_rclick.txt'))
    $rclickRise =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_rclick_rise.txt'))
    $rclickHide =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_rclick_hide.txt'))
    $rclickGone =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'main_menu_rclick_gone.txt'))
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
    $controlsMenu =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_menu.txt'))
    $controlsMovement =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_movement.txt'))
    $controlsCapture =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_capture.txt'))
    $controlsBound =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_bound.txt'))
    $controlsDeleted =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_deleted.txt'))
    $controlsReset =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_reset.txt'))
    $controlsUtility =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_utility.txt'))
    $controlsCombat =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_combat.txt'))
    $controlsCamera =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_camera.txt'))
    $controlsMisc =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_misc.txt'))
    $controlsBack =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_back.txt'))
    $controlsMenuBack =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'controls_menu_back.txt'))
    $credits = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits.txt'))
    $credits0 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits0.txt'))
    $credits1 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits1.txt'))
    $credits2 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits2.txt'))
    $credits3 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits3.txt'))
    $credits4 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits4.txt'))
    $credits5 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits5.txt'))
    $credits6 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits6.txt'))
    $credits7 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits7.txt'))
    $credits8 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits8.txt'))
    $creditsBack =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits_back.txt'))
    $credits6Back =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'credits6_back.txt'))
    $load = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'load_menu.txt'))
    $intro = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'intro.txt'))
    $introNext = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'intro_next.txt'))
    $introNext2 = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'intro_next2.txt'))
    $introPrev = [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'intro_prev.txt'))
    $introGenesis =
        [System.IO.File]::ReadAllBytes((Join-Path $modeOut 'intro_genesis.txt'))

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
    if (-not (Test-ContainsAscii $hoverWord 'focus=new_game')) {
        throw "hover did not focus the lower half of new_game ($mode)"
    }
    if (-not (Test-ContainsAscii $select 'focus=settings')) {
        throw "first left click ($mode) did not select the row"
    }
    if (-not (Test-ContainsAscii $select 'press=,target=0')) {
        throw "first left click ($mode) started a press instead of selecting"
    }
    if (-not (Test-ContainsAscii $bug 'global=Bug00')) {
        throw "decorative bug click ($mode) did not hit the legacy object"
    }
    if ((Get-BytesHash $bug) -eq (Get-BytesHash $bugDone)) {
        throw "decorative bug click ($mode) did not animate"
    }
    if (-not (Test-ContainsAscii $bugDone 'global=Bug00,40,402,scale=256')) {
        throw "decorative bug click ($mode) did not restore"
    }
    if (-not (Test-ContainsAscii $rclickRise 'scale=37,smooth=0')) {
        throw "right-click ($mode) did not rise the row before dissolving it"
    }
    if (-not (Test-ContainsAscii $rclick 'scale=256,smooth=4')) {
        throw "right-click ($mode) did not dissolve the row"
    }
    if (-not (Test-ContainsAscii $rclickHide 'scale=96,smooth=4')) {
        throw "right-click ($mode) did not run the hide animation"
    }
    if (-not (Test-ContainsAscii $rclickGone 'screen=main_menu')) {
        throw "right-click ($mode) switched screens before the final hold"
    }
    if (-not (Test-ContainsAscii $rclickGone 'scale=0,smooth=4')) {
        throw "right-click ($mode) did not reach the fully hidden state"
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
    if (-not (Test-ContainsAscii $controlsMenu 'screen=controls')) {
        throw "controls menu dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $controlsMenu 'widget=movement,button,0,95,800,40')) {
        throw "controls menu dump ($mode) is missing the movement row"
    }
    if (-not (Test-ContainsAscii $controlsMovement 'screen=controls_movement')) {
        throw "controls movement dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $controlsMovement 'widget=key_3_0,key,385,60,200,40,Up')) {
        throw "controls movement dump ($mode) is missing the forward binding"
    }
    if (-not (Test-ContainsAscii $controlsMovement 'capture=')) {
        throw "controls movement dump ($mode) is unexpectedly capturing"
    }
    if (-not (Test-ContainsAscii $controlsCapture 'capture=key_3_0')) {
        throw "controls click ($mode) did not start key capture"
    }
    if (-not (Test-ContainsAscii $controlsBound 'widget=key_3_0,key,385,60,200,40,W,')) {
        throw "controls rebinding ($mode) did not store the new key"
    }
    if ($mode -eq 'en') {
        if (-not (Test-ContainsAscii $controlsDeleted 'widget=key_3_0,key,385,60,200,40,NONE,')) {
            throw "controls right click ($mode) did not clear the binding"
        }
    } else {
        # CP866 bytes for "НЕТ" between the label separators.
        $net = [byte[]](0x2C, 0x8D, 0x85, 0x92, 0x2C)
        if (-not (Test-ContainsBytes $controlsDeleted $net)) {
            throw "controls right click ($mode) did not clear the binding"
        }
    }
    if (-not (Test-ContainsAscii $controlsReset 'widget=key_3_0,key,385,60,200,40,Up,')) {
        throw "controls reset ($mode) did not restore the default binding"
    }
    if (-not (Test-ContainsAscii $controlsUtility 'screen=controls_utility')) {
        throw "controls more ($mode) did not open the utility page"
    }
    if (-not (Test-ContainsAscii $controlsCombat 'screen=controls_combat')) {
        throw "controls more ($mode) did not open the combat page"
    }
    if (-not (Test-ContainsAscii $controlsCamera 'screen=controls_camera')) {
        throw "controls more ($mode) did not open the camera page"
    }
    if (-not (Test-ContainsAscii $controlsMisc 'screen=controls_misc')) {
        throw "controls more ($mode) did not open the misc page"
    }
    # Every action label must fit in the 355px column and every key in its
    # 200/195px slot, otherwise the live catalog would overlap the bindings.
    $cp866 = [System.Text.Encoding]::GetEncoding(866)
    foreach ($dump in @(
        $controlsMovement, $controlsUtility, $controlsCombat,
        $controlsCamera, $controlsMisc
    )) {
        foreach ($line in ($cp866.GetString($dump) -split "`n")) {
            if ($line -match '^widget=label_.*width=(\d+)') {
                if ([int]$Matches[1] -gt 355) {
                    throw "controls label ($mode) overflows its column: $line"
                }
            } elseif ($line -match '^widget=key_\d+_1,.*width=(\d+)') {
                if ([int]$Matches[1] -gt 195) {
                    throw "controls key ($mode) overflows its slot: $line"
                }
            } elseif ($line -match '^widget=key_\d+_0,.*width=(\d+)') {
                if ([int]$Matches[1] -gt 200) {
                    throw "controls key ($mode) overflows its slot: $line"
                }
            }
        }
    }
    if (-not (Test-ContainsAscii $controlsBack 'screen=controls')) {
        throw "controls back ($mode) did not return to the category menu"
    }
    if (-not (Test-ContainsAscii $controlsMenuBack 'screen=options')) {
        throw "controls menu back ($mode) did not return to options"
    }
    if (-not (Test-ContainsAscii $credits 'screen=credits')) {
        throw "credits dump ($mode) is missing the hub"
    }
    if (-not (Test-ContainsAscii $credits 'widget=logo0,image')) {
        throw "credits hub ($mode) is missing the logo actions"
    }
    if (-not (Test-ContainsAscii $credits0 'screen=credits0')) {
        throw "credits logo click ($mode) did not open page 0"
    }
    if (-not (Test-ContainsAscii $credits0 'file=resource/iscreen/text/credits1.txt')) {
        throw "credits page 0 ($mode) is missing its text block"
    }
    if (-not (Test-ContainsAscii $credits4 'screen=credits4')) {
        throw "credits more ($mode) did not open page 4"
    }
    if (-not (Test-ContainsAscii $credits3 'file=resource/iscreen/text/credits32.txt')) {
        throw "credits page 3 ($mode) is missing its second column"
    }
    if (-not (Test-ContainsAscii $credits1 'file=resource/iscreen/text/credits42.txt')) {
        throw "credits page 1 ($mode) is missing its second text block"
    }
    if (-not (Test-ContainsAscii $credits2 'file=resource/iscreen/text/credits52.txt')) {
        throw "credits page 2 ($mode) is missing its second text block"
    }
    if (-not (Test-ContainsAscii $credits5 'file=resource/iscreen/text/credits6.txt')) {
        throw "credits page 5 ($mode) is missing its text block"
    }
    if (-not (Test-ContainsAscii $credits6 'file=resource/iscreen/text/credits7.txt')) {
        throw "credits page 6 ($mode) is missing its text block"
    }
    if (-not (Test-ContainsAscii $credits7 'screen=credits7')) {
        throw "credits more ($mode) did not open page 7"
    }
    if (-not (Test-ContainsAscii $credits8 'file=resource/iscreen/text/credits92.txt')) {
        throw "credits page 8 ($mode) is missing its second column"
    }
    if (-not (Test-ContainsAscii $creditsBack 'screen=credits')) {
        throw "credits back ($mode) did not return to the hub"
    }
    if (-not (Test-ContainsAscii $credits6Back 'screen=credits')) {
        throw "credits back ($mode) did not walk back to the hub"
    }
    if (-not (Test-ContainsAscii $intro 'screen=intro')) {
        throw "intro dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $intro 'reader=text,text=0,page=0')) {
        throw "intro ($mode) did not open Prehistory page 0"
    }
    if (-not (Test-ContainsAscii $introNext 'reader=text,text=0,page=1')) {
        throw "intro next ($mode) did not advance a page"
    }
    if (-not (Test-ContainsAscii $introNext2 'reader=text,text=0,page=2')) {
        throw "intro next ($mode) did not advance the second page"
    }
    if (-not (Test-ContainsAscii $introPrev 'reader=text,text=0,page=1')) {
        throw "intro prev ($mode) did not go back a page"
    }
    if (-not (Test-ContainsAscii $introGenesis 'reader=text,text=1,page=0')) {
        throw "intro next ($mode) did not open Genesis"
    }
    if ($mode -eq 'en') {
        if (-not (Test-ContainsAscii $intro 'Prehistory')) {
            throw 'intro is missing the Prehistory title'
        }
        if (-not (Test-ContainsAscii $introGenesis 'Genesis')) {
            throw 'intro is missing the Genesis title'
        }
    } else {
        $bytiye = [byte[]](0x81, 0xEB, 0xE2, 0xA8, 0xA5)
        if (-not (Test-ContainsBytes $introGenesis $bytiye)) {
            throw 'Russian intro is missing the Genesis title'
        }
    }
    if ($mode -eq 'ru') {
        # CP866 bytes for "Управление" (the script file itself is UTF-8, but
        # Windows PowerShell reads non-BOM scripts as ANSI, so keep literals as
        # explicit bytes like the other Russian checks).
        $upravlenie = [byte[]](
            0x93, 0xAF, 0xE0, 0xA0, 0xA2, 0xAB, 0xA5, 0xAD, 0xA8, 0xA5
        )
        if (-not (Test-ContainsBytes $controlsMenu $upravlenie)) {
            throw 'Russian controls menu is missing its title'
        }
    }
    if (-not (Test-ContainsAscii $load 'screen=load_menu')) {
        throw "load menu dump ($mode) is missing its screen"
    }
    if (-not (Test-ContainsAscii $load 'widget=title,label,0,20,800,40')) {
        throw "load menu dump ($mode) is missing its title"
    }
    if (-not (Test-ContainsAscii $load 'slot=0,1,FIXTURE ONE,1:02:03:04')) {
        throw "load menu dump ($mode) is missing the first fixture save and time"
    }
    if (-not (Test-ContainsAscii $load 'slot=7,1,AUTOSAVE,3:04:05:06')) {
        throw "load menu dump ($mode) is missing the third fixture save and time"
    }
    if ($mode -eq 'en') {
        if (-not (Test-ContainsAscii $load 'widget=title,label,0,20,800,40,LOAD GAME')) {
            throw 'English load menu dump is missing the LOAD GAME title'
        }
        if (-not (Test-ContainsAscii $load 'slot=8,0,Empty slot')) {
            throw 'English load menu dump is missing the empty-slot label'
        }
    } else {
        # CP866 bytes for "ПРОДОЛЖИТЬ ИГРУ", "ТЕСТ" and "Пустой слот".
        $titleRu = [byte[]](
            0x8F, 0x90, 0x8E, 0x84, 0x8E, 0x8B, 0x86, 0x88, 0x92, 0x9C,
            0x20, 0x88, 0x83, 0x90, 0x93
        )
        if (-not (Test-ContainsBytes $load $titleRu)) {
            throw 'Russian load menu dump is missing its title'
        }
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
        'main_menu.bmp', 'main_menu_press.bmp', 'options.bmp', 'graphics.bmp', 'sound.bmp',
        'sound_volume.bmp', 'controls_menu.bmp', 'controls_movement.bmp',
        'controls_utility.bmp', 'credits.bmp', 'credits0.bmp', 'credits1.bmp',
        'credits2.bmp', 'credits3.bmp', 'credits5.bmp', 'credits6.bmp',
        'credits8.bmp', 'intro.bmp', 'intro_next.bmp', 'intro_genesis.bmp',
        'load_menu.bmp'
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
    # Automated runs render into the software buffers and read them directly.
    # Keep the SDL window unmapped and route audio to the dummy backend so the
    # test does not steal focus or make noise on the developer desktop.
    $env:VANGERS_TEST_HEADLESS = '1'
    $env:SDL_AUDIODRIVER = 'dummy'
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
            -WindowStyle Hidden `
            -ArgumentList $arguments `
            -PassThru -Wait -RedirectStandardOutput $stdout -RedirectStandardError $stderr
        if ($process.ExitCode -ne 0) {
            Get-Content $stderr -ErrorAction SilentlyContinue | Select-Object -Last 20
            throw "UI harness ($mode) exited with code $($process.ExitCode)"
        }
        Test-ModeArtifacts $mode $modeOut
    }

    # The regular fixture runs at 800x600 so screenshots stay deterministic.
    # Re-run the shortest scenario at the desktop resolution to exercise the
    # scaled-renderer mouse conversion (window -> 800x600 iscreen space).
    $probeOut = Join-Path $Out 'desktop-probe'
    New-Item -ItemType Directory -Path $probeOut | Out-Null
    [System.IO.File]::WriteAllText(
        $settings,
        ($fixtureSettings -replace 'resolution = "800x600"', 'resolution = "desktop"'),
        [System.Text.Encoding]::ASCII
    )
    $env:VANGERS_UI_TEST_OUT = $probeOut
    $probeStdout = Join-Path $probeOut 'stdout.log'
    $probeStderr = Join-Path $probeOut 'stderr.log'
    $probeArguments = @(
        '-skipintro', '--scripting=on', '--ui-renderer=on', "--ui-test=$probeScenario"
    )
    $probe = Start-Process -FilePath $Exe `
        -WorkingDirectory $Bin `
        -WindowStyle Hidden `
        -ArgumentList $probeArguments `
        -PassThru -Wait -RedirectStandardOutput $probeStdout -RedirectStandardError $probeStderr
    if ($probe.ExitCode -ne 0) {
        Get-Content $probeStderr -ErrorAction SilentlyContinue | Select-Object -Last 20
        throw "desktop mouse scaling probe exited with code $($probe.ExitCode)"
    }
    $probeText = Get-Content $probeStdout -Raw
    foreach ($point in @('300,65', '160,430', '700,590')) {
        if (-not ($probeText -match "mouseprobe layout=$([regex]::Escape($point)) [^\r\n]* pos=$([regex]::Escape($point))")) {
            throw "desktop mouse scaling probe did not round-trip $point"
        }
    }
} finally {
    Remove-Item Env:\VANGERS_UI_TEST_OUT -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_TEST_HEADLESS -ErrorAction SilentlyContinue
    Remove-Item Env:\SDL_AUDIODRIVER -ErrorAction SilentlyContinue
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
        'main_menu', 'main_menu_press', 'main_menu_rclick', 'options', 'options_rclick', 'graphics', 'sound', 'sound_volume',
        'controls_menu', 'controls_movement', 'controls_utility',
        'credits', 'credits0', 'credits1', 'credits2', 'credits3',
        'credits5', 'credits6', 'credits8', 'intro', 'intro_next',
        'intro_genesis', 'load_menu'
    )) {
        Compare-Golden $mode $modeOut $name
    }
}

Write-Output "UI harness artifacts: $Out"
Get-ChildItem $Out -Recurse -File | Select-Object FullName, Length
