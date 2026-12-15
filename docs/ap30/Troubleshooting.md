# Troubleshooting

Start with the installer's **5. Check what is installed**. It reports whether the
player runs stock, Aerogel, or something else.

## The installer says the player is not in maskrom mode

- Use a **data** cable directly on the PC, not a hub or a charger.
- Switch the player fully off first. Then connect it, switch it on, and enter
  maskrom again: hold RIGHT and POWER until the screen goes dark, then keep
  holding RIGHT for about 5 seconds.
- If Windows shows "Unknown Device" with ID `2207 262D`, the driver is missing.
  Use Zadig (see [Installation](Installation.md), step 5).
- If nothing shows up after several tries, hold POWER for 15 seconds, unplug,
  and start again.

## "Read-back does not match" or a read/write failure

- **Do not restart the player.**
- Run the installer again and choose the same action.
- If it keeps failing, choose **2. Restore stock firmware**, or the last-resort
  option **6**.

## The player does not start after installing

- Unplug USB and hold POWER for 15 seconds, then press POWER.
- If it still does not start, enter maskrom and run **2. Restore stock firmware**.
  See [Recovery](Recovery.md).

## The library is empty

- Check the SD card is FAT32 or exFAT (see [SD card](SD-Card.md)).
- Run **Refresh library** from More.
- Check that the files are in a supported format (see [Formats](Formats.md)).
  ALAC, AAC, Vorbis and Opus files are not shown yet.

## Titles in Chinese, Japanese or Korean show as blanks

- `/.rechord/FONT12.BIN` is missing from the SD card. Run **3. Set up the SD card**.

## Album art does not show

- Art must be JPEG. Embedded PNG covers are skipped.
- Put `cover.jpg` in the album folder.

## A track plays but there is no next track

- It was opened from Files and is not in the library index. Run **Refresh library**.

## Faint hiss

- Faint background hiss is audible on very sensitive in-ear monitors. A fix is in
  testing. Lower the volume while it is being tested.

## USB storage is slow

- USB storage runs at full speed (12 Mbit/s). Use a card reader for big copies.

## Installer messages

| Message | Meaning |
|---|---|
| "is not the AP30 v1.7.8 firmware" | Use the official v1.7.8 `HIFIYF18.IMG` |
| "aerogel_ap30.bin is damaged" | Download the release zip again |
| "the player's firmware is neither Aerogel nor stock" | Use **6. Restore stock firmware (full)** |
| "Windows has no driver" | Set up Zadig (see Installation, step 5) |

## Still stuck?

Open an issue on the repository. Include the installer's full output and the
result of **5. Check what is installed**. Do not include your
`HIFIYF18.IMG` or your backups.
