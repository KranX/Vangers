# Runs the deterministic live UI harness against one native menu page.
#
# `VANGERS_UI_TEST_PAGE` makes MainMenuRTO select the named native screen and
# hand its NativeMapPage renderer to the shared scenario runner. The setup calls
# prepare() and the page renderer recaptures the object backgrounds, so the
# golden shows the page as a normal show_screen() would. Set
# `VANGERS_UI_TEST_NATIVE_PAGE=1` to force the old native drawing path for an
# A/B pixel check of a converted layout.
# Goldens live in tests/ui/golden/page.
param(
    [string]$Exe = '',
    [string]$Bin = '',
    [string]$Out = '',
    [Parameter(Mandatory = $true)]
    [string]$Page,
    [Parameter(Mandatory = $true)]
    [string]$Scenario,
    [Parameter(Mandatory = $true)]
    [string]$Name,
    [string[]]$ExtraArgs = @(),
    [switch]$IncludeModRows,
    [switch]$UpdateGolden
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Exe -eq '') { $Exe = Join-Path $root 'build\src\vangers.exe' }
if ($Bin -eq '') { $Bin = Join-Path $root 'vangers\bin' }
if ($Out -eq '') { $Out = Join-Path $root "build\ui-page-$Name-test" }

$scripts = Join-Path $Bin 'scripts'
$scriptsBackup = Join-Path $Bin 'scripts-page-backup'
$savegame = Join-Path $Bin 'savegame'
$saveBackup = Join-Path $Bin 'savegame-page-backup'
$settings = Join-Path $Bin 'settings.toml'
$settingsBackup = Join-Path $Bin 'settings-page-backup.toml'
$goldenDir = Join-Path $PSScriptRoot 'golden\page'

if (-not (Test-Path $Exe)) { throw "game executable not found: $Exe" }
if (-not (Test-Path $Bin)) { throw "runtime directory not found: $Bin" }
if (-not (Test-Path $Scenario)) { throw "scenario not found: $Scenario" }
if ($Name -notmatch '^[a-z0-9_]+$') { throw "invalid golden name: $Name" }
if (Test-Path $scriptsBackup) { throw "stale scripts backup exists: $scriptsBackup" }
if (Test-Path $saveBackup) { throw "stale savegame backup exists: $saveBackup" }
if (Test-Path $settingsBackup) { throw "stale settings backup exists: $settingsBackup" }

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null
$fixtureSavegame = Join-Path $Out 'fixture-savegame'
New-Item -ItemType Directory -Path $fixtureSavegame | Out-Null
New-Item -ItemType Directory -Path $goldenDir -Force | Out-Null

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

function Compare-PageGolden([string]$outDir, [string]$name) {
    Add-Type -AssemblyName System.Drawing
    $actualBmp = Join-Path $outDir "$name.bmp"
    $actualDump = Join-Path $outDir "$name.txt"
    if (-not (Test-Path $actualBmp)) { throw "page screenshot is missing: $actualBmp" }
    if (-not (Test-Path $actualDump)) { throw "page dump is missing: $actualDump" }

    $image = [System.Drawing.Image]::FromFile($actualBmp)
    try {
        if ($image.Width -ne 800 -or $image.Height -ne 600) {
            throw "page is $($image.Width)x$($image.Height), expected 800x600"
        }
    } finally {
        $image.Dispose()
    }

    $goldenBmp = Join-Path $goldenDir "$name.png"
    $goldenDump = Join-Path $goldenDir "$name.txt"
    if ($UpdateGolden) {
        $image = [System.Drawing.Image]::FromFile($actualBmp)
        try {
            $image.Save($goldenBmp, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $image.Dispose()
        }
        Copy-Item -LiteralPath $actualDump -Destination $goldenDump -Force
        Write-Output "updated golden: $goldenBmp"
        return
    }

    if (-not (Test-Path $goldenBmp)) {
        throw "golden image missing: $goldenBmp (run with -UpdateGolden)"
    }
    if (-not (Test-Path $goldenDump)) {
        throw "golden dump missing: $goldenDump (run with -UpdateGolden)"
    }

    $actualBytes = Get-BitmapBytes $actualBmp
    $goldenBytes = Get-BitmapBytes $goldenBmp
    if ($actualBytes.Length -ne $goldenBytes.Length) {
        throw "$name screenshot size differs from golden"
    }
    $actualHash = Get-BytesHash $actualBytes
    $goldenHash = Get-BytesHash $goldenBytes
    if ($actualHash -ne $goldenHash) {
        throw "$name screenshot differs from golden ($actualHash != $goldenHash)"
    }

    $actualText = [System.IO.File]::ReadAllText($actualDump)
    $goldenText = [System.IO.File]::ReadAllText($goldenDump)
    if ($actualText -ne $goldenText) {
        throw "$name dump differs from golden"
    }
}

$ran = $false
try {
    if (Test-Path $scripts) { Rename-Item -LiteralPath $scripts -NewName 'scripts-page-backup' }
    New-Item -ItemType Junction -Path $scripts -Target (Join-Path $root 'scripts') | Out-Null
    if (Test-Path $savegame) { Rename-Item -LiteralPath $savegame -NewName 'savegame-page-backup' }
    New-Item -ItemType Junction -Path $savegame -Target $fixtureSavegame | Out-Null
    if (Test-Path $settings) { Move-Item -LiteralPath $settings -Destination $settingsBackup }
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
sound_enabled = false
sound_volume = 13
music_enabled = false
music_volume = 26
panning = true
engine_noise = false
background_sound = false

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

    $env:VANGERS_UI_TEST_PAGE = $Page
    $env:VANGERS_UI_TEST_OUT = $Out
    if (-not $IncludeModRows) {
        $env:VANGERS_UI_TEST_NO_MOD_ROWS = '1'
    }
    $env:VANGERS_TEST_HEADLESS = '1'
    $env:SDL_AUDIODRIVER = 'dummy'
    $env:PATH = "$Bin;C:\msys64\ucrt64\bin;$env:PATH"
    $stdout = Join-Path $Out 'stdout.log'
    $stderr = Join-Path $Out 'stderr.log'
    $arguments = @(
        '-skipintro', '--scripting=on', '--ui-renderer=on', "--ui-test=$Scenario"
    ) + $ExtraArgs
    $process = Start-Process -FilePath $Exe `
        -WorkingDirectory $Bin `
        -WindowStyle Hidden `
        -ArgumentList $arguments `
        -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    if (-not $process.WaitForExit(60000)) {
        Stop-Process -Id $process.Id -Force
        throw "page harness timed out"
    }
    $process.WaitForExit()
    $process.Refresh()
    $exitCode = $process.ExitCode
    if ($null -ne $exitCode -and $exitCode -ne 0) {
        Get-Content $stderr -ErrorAction SilentlyContinue | Select-Object -Last 20
        throw "page harness exited with code $exitCode"
    }
    $ran = $true
} finally {
    Remove-Item Env:\VANGERS_UI_TEST_PAGE -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_NO_MOD_ROWS -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_UI_TEST_OUT -ErrorAction SilentlyContinue
    Remove-Item Env:\VANGERS_TEST_HEADLESS -ErrorAction SilentlyContinue
    Remove-Item Env:\SDL_AUDIODRIVER -ErrorAction SilentlyContinue
    if (Test-Path $scripts) { & cmd.exe /c rmdir "$scripts" }
    if (Test-Path $scriptsBackup) { Rename-Item -LiteralPath $scriptsBackup -NewName 'scripts' }
    if (Test-Path $savegame) { & cmd.exe /c rmdir "$savegame" }
    if (Test-Path $saveBackup) { Rename-Item -LiteralPath $saveBackup -NewName 'savegame' }
    if (Test-Path $settings) { Remove-Item -LiteralPath $settings -Force }
    if (Test-Path $settingsBackup) {
        Move-Item -LiteralPath $settingsBackup -Destination $settings
    }
}

if ($ran) {
    Compare-PageGolden $Out $Name
    Write-Output "page harness artifacts: $Out"
}
