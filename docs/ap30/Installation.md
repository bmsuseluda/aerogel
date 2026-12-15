# Installing Aerogel on the Hidizs AP30

This guide takes about 30 minutes the first time. Read it all before you start.

> Aerogel is experimental. The installer backs up your player first and can
> restore stock firmware. See [Recovery](Recovery.md) if anything goes wrong.

## What you need

- A Windows 10 or 11 PC and a **data** USB cable (not a charge-only cable).
- The AP30 with some charge (at least half).
- The official firmware file **`HIFIYF18.IMG`** (AP30 firmware v1.7.8), from Hidizs.
  Aerogel does not include Hidizs firmware, so you supply your own copy.
- A microSD card, formatted FAT32 or exFAT. See [SD card](SD-Card.md).
- The Aerogel release zip, `aerogel-ap30-<version>.zip`, from the
  [Releases](../../../../releases) page.

## Step 1: Get the firmware file

1. Download the AP30 firmware v1.7.8 from Hidizs.
2. Find `HIFIYF18.IMG` in the download.
3. Keep it in your Downloads folder, or put it in the Aerogel folder (step 3).

The installer checks the file's SHA-256 checksum. If the file is a different
version, it refuses to continue.

## Step 2: Extract the release

1. Right-click `aerogel-ap30-<version>.zip` and choose **Extract All**.
2. Keep the whole folder together. Do not move single files out of it.

You should see `Install-Aerogel.cmd`, `Install-Aerogel.ps1`, `aerogel_ap30.bin`,
`rkdeveloptool\`, and `sd\`.

## Step 3: Run the installer

1. Double-click **`Install-Aerogel.cmd`**.
2. Choose **1. Install or update Aerogel**.
3. The installer finds `HIFIYF18.IMG`. If it cannot, it opens a file picker.
4. The installer reads the player's firmware and saves a backup in the
   `backups\` folder. Keep this folder.
5. Confirm when asked. The installer writes about 400 KB of firmware and reads
   it back to check.

Do not unplug the player or the cable while it writes.

## Step 4: Enter recovery (maskrom) mode

The installer waits for the player. It shows these steps:

1. Connect the player to the PC with the data cable, and switch it on.
2. Hold **D-pad RIGHT** and **POWER** together until the screen goes dark.
3. Release POWER, but keep holding RIGHT for about 5 more seconds.
4. The screen stays dark. That is normal.

Windows should show a new USB device with the ID `2207 262D`.

## Step 5: One-time Windows driver (Zadig)

If Windows has no driver for the device, the installer says so. This is a
one-time setup:

1. Download [Zadig](https://zadig.akeo.ie) and run it.
2. Choose **Options > List All Devices**.
3. Pick the device with USB ID **2207 262D** (often shown as "Unknown Device").
4. Set the driver to **WinUSB**, then click **Install Driver** (or **Replace Driver**).
5. Wait for it to finish, then go back to the installer.

You only do this once per PC. The installer then sees the player on its own.

## Step 6: Restart the player

When the installer reports success:

1. Unplug the USB cable.
2. Hold **POWER** for 10 to 15 seconds to force it off.
3. Press **POWER** to switch it on. Aerogel starts.

## Step 7: Set up the SD card

Run the installer again and choose **3. Set up the SD card**. It copies the
files Aerogel needs (`/.rechord`) to the card. Then put your music on the card.
See [SD card](SD-Card.md).

Then on the player, go to **Home > More > Refresh library** to build the library.

## Updating Aerogel

Run the installer with the new release zip. It detects the current build,
backs it up, and updates it. Your SD card files are kept. Updating to the same
build does nothing.

## Going back to stock

Choose **2. Restore stock firmware** in the installer. See [Recovery](Recovery.md).

## Installer menu

| Option | What it does |
|---|---|
| 1 | Install or update Aerogel |
| 2 | Restore stock firmware v1.7.8 |
| 3 | Set up the SD card |
| 4 | Back up the player's firmware only |
| 5 | Check what is installed |
| 6 | Restore stock firmware, full rewrite (last resort) |

## Command line (optional)

```
Install-Aerogel.ps1 -Action Install
Install-Aerogel.ps1 -Action Restore
Install-Aerogel.ps1 -Action SdCard -SdDrive E:
Install-Aerogel.ps1 -Action Check
```

If something fails, see [Troubleshooting](Troubleshooting.md).
