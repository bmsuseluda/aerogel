# SD card

Aerogel keeps your music **and its own data** (settings, library index,
resume state, log) on the microSD card. It does not use the AP30's internal
storage, which sits behind a closed Rockchip flash layer.

## Requirements

| | Requirement |
|---|---|
| Card type | microSD, SDHC or SDXC |
| Capacity | No fixed limit. Larger libraries take longer to index |
| File system | **FAT32 or exFAT**. NTFS, ext4 and APFS are **not** supported |
| Partitioning | One partition. An MBR partition table or a "superfloppy" (no partition table) both work |
| Allocation unit | Any. The Windows default is fine |
| Free space | **8 MB or more** for `/.rechord` (font about 1.5 MB, index, log), plus your music |
| Write protection | Must be writable. Aerogel writes settings and the index to the card |

Cards over 32 GB are usually sold as exFAT and work as they are. To format
a card, use the Windows format dialog (FAT32 for 32 GB and smaller, exFAT
above that) or the SD Association's *SD Memory Card Formatter*. **Formatting
erases the card, so copy your files off first.**

Without a card, Aerogel still boots and its menus work, but there is
nothing to play, and settings are not saved.

## Folder layout

Any layout works. A common one:

```text
SD card
├── .rechord/             Aerogel's folder (created on first boot)
│   ├── FONT12.BIN        optional CJK font (from the release zip)
│   ├── FONT12-OFL.txt    its license
│   ├── rechord.cfg       settings            (written by the player)
│   ├── state             resume position     (written by the player)
│   ├── INDEX.A, INDEX.B  library index       (written by the player)
│   └── LOG               diagnostic log      (written by the player)
└── Music/
    └── Artist/
        └── Album/
            ├── 01 Track.flac
            ├── 02 Track.flac
            └── cover.jpg
```

Limits:

- Folders can be up to **8 levels** deep.
- A file's full path (`Music/Artist/Album/01 Track.flac`) can be up to
  **about 200 characters**. Longer paths are skipped by the library, but
  you can still open them from **Files**.
- Library tags (artist, album, …) are shortened to 24 bytes for the lists.
  Now Playing shows the full title.
- Long file names and Unicode names are supported. Chinese, Japanese and
  Korean characters show only when `FONT12.BIN` is present.

## Setting up the card

The easiest way is the installer: **3. Set up the SD card**. It checks
that the file system is FAT32 or exFAT, copies `.rechord/FONT12.BIN`, and
creates `Music/`.

By hand: copy the `sd/.rechord` folder from the release zip to the root of the
card, so that the card has `\.rechord\FONT12.BIN`.

To get music onto the card, either:

- take the card out and use a **card reader** (fastest), or
- with Aerogel running, plug in USB and pick **USB storage**. This runs at
  full speed, about 1 MB/s, so it is fine for a few albums. Eject the drive
  in Windows before you unplug.

## After copying music

On the player: **Home → More → Refresh library**. It reads new or changed
files, and its progress shows on screen. Run it again whenever you add,
rename or delete music. Until you do, new files can be opened from **Files**
but don't appear under Artists or Albums.

## Album art

For each track Aerogel uses the first of these that it finds:

1. a JPEG embedded in the file (a FLAC PICTURE block, or an ID3 APIC frame in
   MP3, DSF or DFF);
2. `cover.jpg` in the same folder;
3. `folder.jpg` in the same folder.

PNG covers are skipped, so add a `cover.jpg`. Baseline JPEG gives the best
quality. Progressive JPEG works but is shown at reduced detail. About
500×500 pixels is plenty, since the screen is 296×240.

## Fallbacks

| Missing or broken | What happens |
|---|---|
| `FONT12.BIN` | The built-in 8×8 Latin font is used. CJK characters show as boxes |
| `rechord.cfg` | Defaults are used, and the file is created again on the next save |
| `INDEX.A/B` | The library is empty until you run **Refresh library**. A damaged index is detected (CRC check) and ignored |
| `state` | Nothing to resume. The player starts at Home |
| The whole `.rechord` | Created again on first boot |

You can delete `.rechord` at any time to reset Aerogel completely. Keep a
copy of `FONT12.BIN` if you want to put it back.
