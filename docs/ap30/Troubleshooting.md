# Troubleshooting

## Installer

### "Could not find HIFIYF18.IMG" / "not the AP30 v1.7.8 firmware"

The installer needs the official v1.7.8 file, unmodified. Other versions
(for example `HIFIYF15.IMG` or `HIFIYF26.IMG`) are refused, because Aerogel is
built against the v1.7.8 layout. Download v1.7.8 again from Hidizs. Its
SHA-256 is listed in [Installation](Installation.md).

### Windows says the script is not digitally signed / blocked

Start the installer with `Install-Aerogel.cmd`, which runs PowerShell with
`-ExecutionPolicy Bypass` for that one window. If SmartScreen appears, click
*More info → Run anyway*. You can also right-click the zip before you
extract it, choose *Properties* and tick *Unblock*.

### The installer keeps "Waiting for the player…"

- Check the cable. Many USB-C cables only charge, so try another cable.

- Plug straight into the PC, not through a hub or dock.

- Redo the key combination: with USB connected and the player **on**, hold
  **Right + Power**. When the player switches off (about 5 s), release
  **Power only**, and keep holding **Right** until the PC plays its
  "device connected" sound.

- In Device Manager, a new device should appear when you do this. If nothing
  appears at all, the player is not in maskrom mode yet.

### "Windows has no driver for it yet"

Install WinUSB with Zadig ([Installation, step 4](Installation.md#step-4-driver-first-time-only)).
In Zadig, tick *Options → List All Devices*, or the device does not show.
Pick the entry with USB ID **2207 262D** and nothing else.

### "the player did not answer the test command" / "reading … failed"

Unplug the player, hold Power for 15 s, enter maskrom mode again and re-run.
A different USB port (a rear port on a desktop) often helps.

### "the player's firmware is not stock v1.7.8 and not Aerogel"

Your player runs another stock version, or something else. Nothing was
written, but a backup was saved. Choose one:

- update the player to stock v1.7.8 with the official Hidizs method, then
  install; or

- use menu option **6. Restore stock firmware (full rewrite)**, which writes
  the complete v1.7.8 firmware slot, then install.

### "The read-back does not match"

Do **not** restart the player. Run the same action again. If it fails twice,
choose **2. Restore stock firmware** (or **6.**). Maskrom mode still works
even if the write was incomplete, so the player can always be rewritten.

## On the player

### The screen stays black after installing

The player is probably still in maskrom mode. Unplug USB, hold Power for 10
to 15 s, then press Power. If it still does not start, see [Recovery](Recovery.md).

### "No index" / the library is empty

Run **Home → More → Refresh library**. The library is built from the SD card
and starts empty.

### New music or a new format doesn't show up

Run **Refresh library**. After updating Aerogel to a version that adds formats,
use **More → System → Rebuild index**.

### Next / previous does nothing

The track was opened from **Files** and isn't in the library index yet, so
it plays on its own. Run **Refresh library**, or open it from Library.

### A track says it cannot be opened

Check [Formats](Formats.md). Common causes are ALAC/AAC in `.m4a`, Ogg or
Opus, 352.8/384 kHz files, FLAC with 32768-sample blocks, float WAV and
DST-compressed DFF.

### No album art

Only JPEG covers are shown. If the file has a PNG cover, put a `cover.jpg`
(baseline JPEG, about 500×500) in the album folder.

### Chinese / Japanese / Korean text shows as boxes

Copy `.rechord/FONT12.BIN` to the SD card ([SD card](SD-Card.md)).

### Hiss in quiet passages

A faint hiss on sensitive IEMs is a known issue that is being worked on. It
comes from CPU activity. Report it with your IEM model and the `LOG` file.

### Clicks when changing volume

Some small clicks remain on large volume jumps. Turn the wheel slowly.

### Settings are not saved

The SD card is missing, write-protected, or formatted NTFS. See [SD card](SD-Card.md).

## USB

### The PC doesn't see "Aerogel USB DAC"

Choose **USB DAC** on the player after plugging in. On Windows 10/11 it
installs by itself as a UAC2 device. Try another cable or port. Some hubs
don't pass high-speed audio.

### USB storage is slow

Transfers run at USB full speed (about 1 MB/s) for now. Use a card reader
for large copies.

## Reporting a bug

Open an issue at <https://github.com/mime-r/aerogel/issues> and include:

- the Aerogel release name (e.g. `aerogel-ap30-v0.1.0`);

- what you did and what happened;

- `/.rechord/LOG` from the SD card;

- for playback problems, the file's format (codec, bit depth, rate) and,
  if you can share it, a short sample.
