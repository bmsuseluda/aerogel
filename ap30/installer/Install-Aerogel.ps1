<#
.SYNOPSIS
  Aerogel installer for the Hidizs AP30 (Windows 10/11).

.DESCRIPTION
  Installs, updates or removes Aerogel on a Hidizs AP30 over USB, using the
  player's Rockchip recovery ("maskrom") mode.

  Aerogel is distributed WITHOUT any Hidizs code. The installer builds the
  flash image on your PC from YOUR copy of the official firmware file
  HIFIYF18.IMG (AP30 firmware v1.7.8) plus aerogel_ap30.bin.

  Safety rules this script follows:
    * It only talks to a player in maskrom mode (USB ID 2207:262D).
    * Before any write it reads the whole firmware area back and saves it in
      .\backups\ (about 28 MB).
    * It only writes when the player holds stock v1.7.8 or an earlier
      Aerogel. Anything else is refused.
    * It writes 781 sectors of firmware slot 1 (LBA 1..0x30D) and reads them
      back to confirm. The second firmware slot, the music area and the SD
      card are never touched.
    * It never erases, never uploads a loader and never reformats anything.

.EXAMPLE
  .\Install-Aerogel.ps1                  # menu
  .\Install-Aerogel.ps1 -Action Install
  .\Install-Aerogel.ps1 -Action Restore  # back to stock firmware
  .\Install-Aerogel.ps1 -Action SdCard -SdDrive E:
  .\Install-Aerogel.ps1 -Action Image -OutDir out   # build only, no player
#>
[CmdletBinding()]
param(
    [ValidateSet('Menu', 'Install', 'Restore', 'RestoreFull', 'RestoreBackup', 'Backup', 'Check', 'SdCard', 'Image')]
    [string]$Action = 'Menu',
    [string]$Stock,           # path to HIFIYF18.IMG (searched for if omitted)
    [string]$Bin,             # path to aerogel_ap30.bin (default: next to this script)
    [string]$SdDrive,         # e.g. E:  (SdCard action)
    [string]$BackupFile,      # RestoreBackup action
    [string]$OutDir,          # Image action
    [switch]$Yes              # do not ask for confirmation
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2

# ---- constants (stock AP30 firmware v1.7.8, HIFIYF18.IMG) ------------------
$STOCK_SHA   = 'C7601873CB3BE8D1320225C69669E504576F7BCB1126595A9040492338E79840'
$FW1_SECTORS = 57344          # firmware slot 1 = IMG bytes 0 .. 57344*512
$RUN_BASE    = 0x03050000     # module 0 run address
$STACK_TOP   = 0x03004000     # first word of every Aerogel build
$LEN_FIELD   = 0x210          # module 0 code length (module table entry 0, word 2)
$WIN_OFF     = 0x29A8C        # module 0 code in the IMG
$WIN_MAX     = 0x38000        # largest code window (ends at 0x03088000)
$FIRST_LBA   = 1
$LAST_LBA    = [int][Math]::Floor(($WIN_OFF + $WIN_MAX - 1) / 512)   # 0x30D
$COUNT       = $LAST_LBA - $FIRST_LBA + 1                             # 781

$Here    = $PSScriptRoot
$Tool    = Join-Path $Here 'rkdeveloptool\rkdeveloptool.exe'
$Work    = Join-Path $Here 'work'
$Backups = Join-Path $Here 'backups'

# ---- output helpers ---------------------------------------------------------
function Say($m)  { Write-Host $m }
function Good($m) { Write-Host $m -ForegroundColor Green }
function Warn($m) { Write-Host $m -ForegroundColor Yellow }
function Fail($m) { Write-Host ""; Write-Host "STOPPED: $m" -ForegroundColor Red; Write-Host "Nothing more was written to the player."; throw 'aerogel-stop' }
function Step($m) { Write-Host ""; Write-Host "== $m ==" -ForegroundColor Cyan }
function Confirm-Action($q) {
    if ($Yes) { return $true }
    $a = Read-Host "$q [y/N]"
    return $a -match '^(y|yes)$'
}
function Hex($v) { '0x{0:X}' -f $v }

function Get-Sha([byte[]]$b, [int]$off = 0, [int]$len = -1) {
    if ($len -lt 0) { $len = $b.Length - $off }
    $h = [Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($h.ComputeHash($b, $off, $len)) -replace '-', '') }
    finally { $h.Dispose() }
}
function Get-FileSha($p) { (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash }
function U32([byte[]]$b, [int]$o) { [BitConverter]::ToUInt32($b, $o) }
function Slice([byte[]]$b, [int]$o, [int]$n) { $r = New-Object byte[] $n; [Array]::Copy($b, $o, $r, 0, $n); return $r }

# ---- inputs -----------------------------------------------------------------
function Find-Stock {
    if ($Stock) {
        if (-not (Test-Path -LiteralPath $Stock)) { Fail "stock firmware file not found: $Stock" }
        return (Resolve-Path -LiteralPath $Stock).Path
    }
    $dirs = @($Here, (Split-Path $Here), (Join-Path $env:USERPROFILE 'Downloads'), (Join-Path $env:USERPROFILE 'Desktop'), (Get-Location).Path)
    foreach ($d in $dirs) {
        if (-not $d -or -not (Test-Path -LiteralPath $d)) { continue }
        $f = Get-ChildItem -LiteralPath $d -Filter 'HIFIYF18*.IMG' -File -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($f) { return $f.FullName }
    }
    Warn "Could not find HIFIYF18.IMG (the official AP30 firmware v1.7.8 update file)."
    Say  "Download it from Hidizs (AP30 firmware v1.7.8), then choose it in the window that opens,"
    Say  "or put it next to this script and run the installer again."
    try {
        Add-Type -AssemblyName System.Windows.Forms
        $dlg = New-Object System.Windows.Forms.OpenFileDialog
        $dlg.Title = 'Select HIFIYF18.IMG (Hidizs AP30 firmware v1.7.8)'
        $dlg.Filter = 'AP30 firmware (*.IMG)|*.IMG|All files (*.*)|*.*'
        if ($dlg.ShowDialog() -eq 'OK') { return $dlg.FileName }
    } catch { }
    Fail "HIFIYF18.IMG is needed. See docs/ap30/Installation.md, step 1."
}

function Read-Stock {
    $p = Find-Stock
    Say "Stock firmware: $p"
    if ((Get-FileSha $p) -ne $STOCK_SHA) {
        Fail "$p is not the AP30 v1.7.8 firmware (SHA-256 does not match). Aerogel is built against v1.7.8 only."
    }
    $b = [IO.File]::ReadAllBytes($p)
    # The layout this script relies on.
    $base = U32 $b 0x200
    if ($base -ne $RUN_BASE -or (U32 $b 0x20C) -ne $RUN_BASE) { Fail "unexpected module table in the stock file" }
    $codeLoad = U32 $b 0x208
    if (0x200 + $codeLoad - $base -ne $WIN_OFF) { Fail "unexpected module 0 offset in the stock file" }
    $dataOff = 0x200 + (U32 $b 0x214) - $base
    $dataLen = U32 $b 0x21C
    if ((U32 $b 0x218) -ne $STACK_TOP -or $dataOff -lt $WIN_OFF -or $dataOff + $dataLen -gt $WIN_OFF + $WIN_MAX) {
        Fail "unexpected module 0 data section in the stock file"
    }
    return @{ Bytes = $b; DataOff = $dataOff }
}

function Read-Bin {
    $p = if ($Bin) { $Bin } else { Join-Path $Here 'aerogel_ap30.bin' }
    if (-not (Test-Path -LiteralPath $p)) { Fail "aerogel_ap30.bin not found ($p). Download the release zip and extract all of it." }
    $b = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $p).Path)
    $sumFile = Join-Path (Split-Path (Resolve-Path -LiteralPath $p).Path) 'aerogel_ap30.bin.sha256'
    if (Test-Path -LiteralPath $sumFile) {
        $want = ((Get-Content -LiteralPath $sumFile -Raw).Trim() -split '\s+')[0].ToUpper()
        if ((Get-Sha $b) -ne $want) { Fail "aerogel_ap30.bin is damaged (checksum mismatch). Download it again." }
    }
    if ($b.Length -lt 1024 -or $b.Length -gt $WIN_MAX) { Fail "aerogel_ap30.bin has the wrong size ($($b.Length) bytes)" }
    if ((U32 $b 0) -ne $STACK_TOP) { Fail "aerogel_ap30.bin is not an Aerogel build (bad vector table)" }
    Say ("Aerogel build: {0} ({1} bytes)" -f $p, $b.Length)
    return $b
}

# ---- image ------------------------------------------------------------------
# Stock fw1 with module 0 replaced by Aerogel. Same result as ap30/tools/make_image.py.
function New-Fw1Image($stock, [byte[]]$prog) {
    $img = Slice $stock.Bytes 0 ($FW1_SECTORS * 512)
    $len = ($prog.Length + 3) -band (-bnot 3)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$len), 0, $img, $LEN_FIELD, 4)
    [Array]::Clear($img, $WIN_OFF, $len)
    [Array]::Copy($prog, 0, $img, $WIN_OFF, $prog.Length)
    # The boot ROM enters through the first two words of module 0's data section.
    [Array]::Copy($prog, 0, $img, $stock.DataOff, 8)
    return $img
}
function Get-Range([byte[]]$fw1) { Slice $fw1 ($FIRST_LBA * 512) ($COUNT * 512) }

# What the player holds: 'stock', 'aerogel' (only module 0 differs from stock) or 'unknown'.
function Get-State($stock, [byte[]]$live) {
    $s = $stock.Bytes
    if ($live.Length -ne $FW1_SECTORS * 512) { return 'unknown' }
    if ((Get-Sha $live) -eq (Get-Sha $s 0 ($FW1_SECTORS * 512))) { return 'stock' }
    $winEnd = $WIN_OFF + $WIN_MAX
    $parts = @(@(0, $LEN_FIELD), @(($LEN_FIELD + 4), ($WIN_OFF - $LEN_FIELD - 4)), @($winEnd, ($FW1_SECTORS * 512 - $winEnd)))
    foreach ($p in $parts) {
        if ((Get-Sha $live $p[0] $p[1]) -ne (Get-Sha $s $p[0] $p[1])) { return 'unknown' }
    }
    if ((U32 $live $WIN_OFF) -ne $STACK_TOP -or (U32 $live $stock.DataOff) -ne $STACK_TOP) { return 'unknown' }
    return 'aerogel'
}

# ---- player (maskrom) -------------------------------------------------------
function Test-Tool {
    if (-not (Test-Path -LiteralPath $Tool)) { Fail "rkdeveloptool is missing ($Tool). Extract the whole release zip, keep the folders." }
}
function Invoke-Rk([string[]]$a) {
    $out = & $Tool @a 2>&1 | Out-String
    return $out
}
function Get-UsbState {
    $ld = Invoke-Rk @('ld')
    if ($ld -match 'Vid=0x2207,\s*Pid=0x262d.*Maskrom') { return 'ready' }
    $pnp = @(Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -like 'USB\VID_2207&PID_262D*' })
    if ($pnp.Count -gt 0) { return 'nodriver' }
    return 'absent'
}
function Show-MaskromHelp {
    Say ""
    Say "Put the AP30 in recovery (maskrom) mode:"
    Say "  1. Connect the player to this PC with a data USB cable and switch it on."
    Say "  2. Hold D-pad RIGHT and POWER together. After about 5 seconds the player"
    Say "     switches off (screen goes dark)."
    Say "  3. Release POWER only. Keep holding RIGHT until the PC plays its"
    Say "     'device connected' sound, then release RIGHT."
    Say "  The screen stays dark; that is normal."
}
function Show-DriverHelp {
    Warn "The player is in maskrom mode, but Windows has no driver for it yet (one-time setup)."
    Say  "  1. Download Zadig from https://zadig.akeo.ie and run it."
    Say  "  2. Options > List All Devices."
    Say  "  3. Pick the device whose USB ID is 2207 262D (often 'Unknown Device')."
    Say  "  4. Driver: WinUSB. Click 'Install Driver' (or 'Replace Driver') and wait."
    Say  "  Full guide with pictures: docs/ap30/Installation.md"
    if (-not $Yes -and (Confirm-Action "Open the Zadig website now?")) { Start-Process 'https://zadig.akeo.ie' }
}
function Wait-Player {
    Test-Tool
    Step "Looking for the player"
    $st = Get-UsbState
    $deadline = (Get-Date).AddMinutes(5)
    $shown = ''
    while ($st -ne 'ready') {
        if ($st -ne $shown) {
            if ($st -eq 'absent') { Show-MaskromHelp } else { Show-DriverHelp }
            Say ""
            Say "Waiting for the player... (Ctrl+C to cancel)"
            $shown = $st
        }
        if ((Get-Date) -gt $deadline) { Fail "no player in maskrom mode after 5 minutes" }
        Start-Sleep -Seconds 2
        $st = Get-UsbState
    }
    $td = Invoke-Rk @('td')
    if ($td -notmatch 'Test Device OK') { Fail "the player did not answer the test command: $td`nUnplug it, hold POWER 15 s, and enter maskrom again." }
    Good "Player found in maskrom mode."
}
function Read-Sectors([int]$lba, [int]$count, [string]$name) {
    New-Item -ItemType Directory -Force $Work | Out-Null
    $p = Join-Path $Work $name
    Remove-Item -LiteralPath $p -ErrorAction SilentlyContinue
    $null = Invoke-Rk @('rl', "$lba", "$count", $p)
    if (-not (Test-Path -LiteralPath $p) -or (Get-Item -LiteralPath $p).Length -ne [long]$count * 512) {
        Fail ("reading {0} sectors at {1} failed. Re-plug the cable (avoid USB hubs) and try again." -f $count, (Hex $lba))
    }
    return [IO.File]::ReadAllBytes($p)
}
function Read-Fw1 {
    Say "Reading the player's firmware area (28 MB, about 20 s)..."
    return Read-Sectors 0 $FW1_SECTORS 'fw1-live.bin'
}
function Save-Backup([byte[]]$fw1, [string]$state) {
    New-Item -ItemType Directory -Force $Backups | Out-Null
    $name = 'ap30-fw1-{0}-{1}.bin' -f $state, (Get-Date -Format 'yyyyMMdd-HHmmss')
    $p = Join-Path $Backups $name
    [IO.File]::WriteAllBytes($p, $fw1)
    Good "Backup saved: $p"
}
function Write-Sectors([int]$lba, [byte[]]$data, [string]$what) {
    if ($data.Length % 512) { Fail "internal: $what is not whole sectors" }
    $n = $data.Length / 512
    New-Item -ItemType Directory -Force $Work | Out-Null
    $p = Join-Path $Work 'to-write.bin'
    [IO.File]::WriteAllBytes($p, $data)
    Say ("Writing {0}: {1} sectors at {2}... do not unplug" -f $what, $n, (Hex $lba))
    $out = Invoke-Rk @('wl', "$lba", $p)
    $back = Read-Sectors $lba $n 'readback.bin'
    if ((Get-Sha $back) -ne (Get-Sha $data)) {
        Write-Host $out
        Write-Host ""
        Write-Host "The read-back does not match. Do NOT restart the player." -ForegroundColor Red
        Write-Host "Run this installer again and choose the same action; if it keeps failing, use 'Restore stock firmware'." -ForegroundColor Red
        throw 'aerogel-stop'
    }
    Good "Written and verified (read-back identical)."
}
function Show-Restart {
    Say ""
    Say "Restart the player:"
    Say "  1. Unplug the USB cable."
    Say "  2. Hold POWER for 10-15 seconds (forces it off)."
    Say "  3. Press POWER to switch it on."
}

# ---- actions ----------------------------------------------------------------
function Invoke-Install {
    Step "Checking files"
    $stock = Read-Stock
    $prog = Read-Bin
    $img = New-Fw1Image $stock $prog
    $range = Get-Range $img
    Wait-Player
    Step "Checking what is on the player"
    $live = Read-Fw1
    $state = Get-State $stock $live
    if ((Get-Sha (Get-Range $live)) -eq (Get-Sha $range)) {
        Good "This Aerogel build is already installed. Nothing to write."
        Show-Restart; Offer-SdCard; return
    }
    switch ($state) {
        'stock'   { Say "The player runs stock firmware v1.7.8." }
        'aerogel' { Say "The player runs another Aerogel build; it will be updated." }
        default {
            Save-Backup $live 'unknown'
            Fail ("the player's firmware is not stock v1.7.8 and not Aerogel. " +
                  "Update it to v1.7.8 with the official Hidizs updater first, or use 'Restore stock firmware (full)'.")
        }
    }
    Save-Backup $live $state
    if (-not (Confirm-Action "Install Aerogel now?")) { Say "Cancelled. Nothing was written."; return }
    Step "Installing"
    Write-Sectors $FIRST_LBA $range 'Aerogel'
    Good "Aerogel is installed."
    Show-Restart
    Offer-SdCard
}

# The SD card files (fonts, decoders, aerogel.apx) are part of Aerogel and
# must match the firmware, so an install or update is only finished once they
# are on the card: this step is not optional.
function Offer-SdCard {
    if ($SdDrive -and (Invoke-SdCard)) { return }
    Say ""
    Step "Last step: the SD card (required)"
    Say "Aerogel keeps part of itself on the SD card (Library, playlists, quick"
    Say "settings, games, decoders). The files must match this firmware."
    Say "  1. Restart the player as above."
    Say "  2. Plug it in and choose 'USB storage' on the player"
    Say "     (or put its microSD card in a card reader)."
    while ($true) {
        [void](Read-Host "Press Enter when the card shows up on this PC")
        $ok = $false
        try { $ok = Invoke-SdCard } catch { if ("$_" -ne 'aerogel-stop') { Write-Host "Error: $_" -ForegroundColor Red } }
        if ($ok) {
            Good "Aerogel is fully installed."
            return
        }
        Warn "The SD card is not set up yet. The install is not finished without it."
    }
}

function Invoke-Restore {
    Step "Checking files"
    $stock = Read-Stock
    Wait-Player
    Step "Checking what is on the player"
    $live = Read-Fw1
    $state = Get-State $stock $live
    if ($state -eq 'stock') { Good "The player already runs stock firmware v1.7.8. Nothing to write."; Show-Restart; return }
    if ($state -ne 'aerogel') {
        Save-Backup $live 'unknown'
        Fail "the player's firmware is neither Aerogel nor stock v1.7.8. Use 'Restore stock firmware (full)' instead."
    }
    Save-Backup $live $state
    if (-not (Confirm-Action "Put stock firmware v1.7.8 back?")) { Say "Cancelled. Nothing was written."; return }
    Step "Restoring stock firmware"
    Write-Sectors $FIRST_LBA (Slice $stock.Bytes ($FIRST_LBA * 512) ($COUNT * 512)) 'stock firmware'
    Good "Stock firmware restored."
    Show-Restart
}

# Last resort: rewrite the whole firmware slot 1 from the stock file.
function Invoke-RestoreFull([byte[]]$body, [string]$what) {
    Wait-Player
    Step "Reading the player first"
    $live = Read-Fw1
    if ((Get-Sha $live) -eq (Get-Sha $body)) { Good "The player already holds exactly this. Nothing to write."; Show-Restart; return }
    Save-Backup $live 'before-full-restore'
    Warn "This rewrites the whole firmware slot 1 (57344 sectors) with $what."
    Warn "Use it only when the normal install/restore refuses. Your music and the SD card are not touched."
    if (-not $Yes) {
        $a = Read-Host "Type YES to continue"
        if ($a -cne 'YES') { Say "Cancelled. Nothing was written."; return }
    }
    Step "Writing"
    Write-Sectors 0 $body $what
    Good "Done."
    Show-Restart
}

function Invoke-Backup {
    Wait-Player
    $live = Read-Fw1
    $state = 'unknown'
    try { $state = Get-State (Read-Stock) $live } catch { }
    Save-Backup $live $state
}

function Invoke-Check {
    Step "Checking files"
    $stock = Read-Stock
    $prog = $null
    try { $prog = Read-Bin } catch { Warn "(no usable aerogel_ap30.bin; checking the player only)" }
    Wait-Player
    $live = Read-Fw1
    $state = Get-State $stock $live
    Say ""
    Say "Player firmware: $state"
    if ($prog) {
        $same = (Get-Sha (Get-Range $live)) -eq (Get-Sha (Get-Range (New-Fw1Image $stock $prog)))
        Say ("This Aerogel build installed: {0}" -f $(if ($same) { 'yes' } else { 'no' }))
    }
    Show-Restart
}

function Invoke-Image {
    if (-not $OutDir) { Fail "-OutDir is needed for the Image action" }
    $stock = Read-Stock
    $prog = Read-Bin
    $img = New-Fw1Image $stock $prog
    New-Item -ItemType Directory -Force $OutDir | Out-Null
    $range = Get-Range $img
    [IO.File]::WriteAllBytes((Join-Path $OutDir 'image_sectors.bin'), $range)
    Good ("image_sectors.bin: LBA {0}, {1} sectors, SHA-256 {2}" -f $FIRST_LBA, $COUNT, (Get-Sha $range))
}

function Invoke-SdCard {
    $src = Join-Path $Here 'sd'
    if (-not (Test-Path -LiteralPath (Join-Path $src '.rechord'))) { Fail "the sd folder is missing next to this script. Extract the whole release zip." }
    $drive = $SdDrive
    if (-not $drive) {
        $vols = @(Get-Volume -ErrorAction SilentlyContinue | Where-Object { $_.DriveType -eq 'Removable' -and $_.DriveLetter })
        if ($vols.Count -eq 0) {
            Warn "No removable drive found."
            Say  "Insert the microSD card in a card reader, or switch on the player with Aerogel,"
            Say  "plug it in and choose 'USB storage'. Then run this option again."
            return
        }
        Say "Removable drives:"
        $i = 1
        foreach ($v in $vols) {
            Say ("  {0}. {1}:  {2,-6} {3,8:N1} GB  {4}" -f $i, $v.DriveLetter, $v.FileSystem, ($v.Size / 1GB), $v.FileSystemLabel)
            $i++
        }
        $pick = Read-Host "Number of the AP30's SD card (Enter = cancel)"
        if (-not $pick) { return }
        $n = 0
        if (-not [int]::TryParse($pick, [ref]$n) -or $n -lt 1 -or $n -gt $vols.Count) { Fail "no such drive" }
        $drive = "$($vols[$n - 1].DriveLetter):"
    }
    $drive = $drive.TrimEnd('\')
    if ($drive -notmatch '^[A-Za-z]:$') { Fail "drive must look like E:" }
    $vol = Get-Volume -DriveLetter $drive[0] -ErrorAction SilentlyContinue
    if (-not $vol) { Fail "drive $drive not found" }
    if ($vol.FileSystem -notin @('FAT32', 'exFAT', 'FAT')) {
        Fail ("$drive is formatted {0}. Aerogel reads FAT32 and exFAT only. " -f $vol.FileSystem +
              "Back up the card and format it as FAT32 or exFAT first (see docs/ap30/SD-Card.md).")
    }
    if ($vol.DriveType -ne 'Removable') { Warn "$drive is not a removable drive." ; if (-not (Confirm-Action "Use it anyway?")) { return } }
    if ($vol.SizeRemaining -lt 8MB) { Fail "$drive needs at least 8 MB free" }
    $dst = "$drive\.rechord"
    New-Item -ItemType Directory -Force $dst | Out-Null
    # Every file under sd\.rechord, sub-folders included (codecs\*.bin are
    # the decoders for ALAC / AAC / Vorbis / Opus). Other files already on the
    # card's .rechord (library, settings) are left alone.
    $root = (Resolve-Path -LiteralPath (Join-Path $src '.rechord')).Path
    foreach ($f in Get-ChildItem -LiteralPath $root -File -Recurse) {
        $rel = $f.FullName.Substring($root.Length).TrimStart('\')
        $to = Join-Path $dst $rel
        $dir = Split-Path -Parent $to
        if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force $dir | Out-Null }
        Copy-Item -LiteralPath $f.FullName -Destination $to -Force
        Say "  copied $rel"
    }
    foreach ($name in @('Music', 'Playlists', 'Games')) {
        $dir = "$drive\$name"
        if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory $dir | Out-Null; Say "  created $name folder" }
    }
    Good "SD card ready. Put your music anywhere on the card (Music\ is a good place),"
    Good "M3U playlists in Playlists\ and Game Boy games in Games\."
    Good "Eject the card (or unplug the player): the library updates by itself."
    return $true
}

# ---- menu -------------------------------------------------------------------
function Show-Menu {
    while ($true) {
        Write-Host ""
        Write-Host "  Aerogel for the Hidizs AP30" -ForegroundColor Cyan
        Write-Host "  ---------------------------"
        Write-Host "  1. Install or update Aerogel"
        Write-Host "  2. Restore stock firmware (v1.7.8)"
        Write-Host "  3. Set up the SD card (fonts, folders)"
        Write-Host "  4. Back up the player's firmware only"
        Write-Host "  5. Check what is installed"
        Write-Host "  6. Restore stock firmware (full rewrite, last resort)"
        Write-Host "  Q. Quit"
        $c = Read-Host "Choose"
        try {
            switch -Regex ($c) {
                '^1$' { Invoke-Install }
                '^2$' { Invoke-Restore }
                '^3$' { [void](Invoke-SdCard) }
                '^4$' { Invoke-Backup }
                '^5$' { Invoke-Check }
                '^6$' { $s = Read-Stock; Invoke-RestoreFull (Slice $s.Bytes 0 ($FW1_SECTORS * 512)) 'stock firmware v1.7.8' }
                '^[qQ]$' { return }
            }
        } catch {
            if ("$_" -ne 'aerogel-stop') { Write-Host "Error: $_" -ForegroundColor Red }
        }
    }
}

try {
    switch ($Action) {
        'Menu'          { Show-Menu }
        'Install'       { Invoke-Install }
        'Restore'       { Invoke-Restore }
        'RestoreFull'   { $s = Read-Stock; Invoke-RestoreFull (Slice $s.Bytes 0 ($FW1_SECTORS * 512)) 'stock firmware v1.7.8' }
        'RestoreBackup' {
            if (-not $BackupFile -or -not (Test-Path -LiteralPath $BackupFile)) { Fail "-BackupFile <ap30-fw1-*.bin> is needed" }
            $b = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $BackupFile).Path)
            if ($b.Length -ne $FW1_SECTORS * 512) { Fail "$BackupFile is not a firmware backup made by this installer (wrong size)" }
            Invoke-RestoreFull $b "the backup $BackupFile"
        }
        'Backup'        { Invoke-Backup }
        'Check'         { Invoke-Check }
        'SdCard'        { [void](Invoke-SdCard) }
        'Image'         { Invoke-Image }
    }
} catch {
    if ("$_" -ne 'aerogel-stop') { Write-Host "Error: $_" -ForegroundColor Red }
    exit 1
}
