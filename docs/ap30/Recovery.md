# Recovery and going back to stock

## Your safety net

- The installer saves a copy of the player's firmware in `backups\` before every
  write. Keep this folder.
- The player's **recovery (maskrom) mode** lives in the chip's ROM. No firmware
  can change it. If the player will not start, you can always enter maskrom and
  flash again.
- The installer never erases the chip and never touches the music area or the SD
  card.

## Back to stock

1. Connect the player in maskrom mode (see [Installation](Installation.md), step 4).
2. Run the installer and choose **2. Restore stock firmware (v1.7.8)**.
3. Follow the restart steps.

The installer checks that the player runs Aerogel, saves a backup, and writes
back only the stock firmware sectors.

## Last resort: full rewrite

If option 2 refuses (for example, the player runs firmware that is neither
Aerogel nor stock), choose **6. Restore stock firmware (full rewrite)**. It
rewrites the whole firmware slot with stock v1.7.8. You must type `YES` to confirm.

## Restore from a backup

The installer can write any backup it made back to the player:

```
Install-Aerogel.ps1 -Action RestoreBackup -BackupFile backups\ap30-fw1-<name>.bin
```

Backups are 28 MB and always the size of the firmware slot. Other files are
refused.

## The player will not start at all

1. Unplug USB. Hold POWER for 15 seconds.
2. Press POWER.
3. If it still shows nothing, enter maskrom (hold RIGHT and POWER on USB until
   the screen goes dark, then keep holding RIGHT for about 5 seconds).
4. Run the installer and choose **2** (or **6** if 2 refuses).

## After a restore

- Your music and the SD card are unchanged.
- Aerogel's files on the card (`/.rechord`) stay where they are. You can delete
  that folder yourself if you no longer want it.
