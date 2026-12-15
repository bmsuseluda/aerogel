# SD card requirements

Aerogel keeps its library index, settings and fonts on the microSD card. The
AP30 has no other storage that Aerogel uses. Without a card, the library and
settings cannot be saved.

## Requirements

| | |
|---|---|
| Card type | microSD, microSDHC or microSDXC |
| File system | **FAT32** or **exFAT**, with one partition (MBR) |
| Not supported | NTFS, APFS, ext4, or a GPT-only layout |
| Free space | 8 MB or more for Aerogel's files, plus your music |
| Folders | Any layout, up to 8 folders deep |
| Path length | About 200 characters at most |

Aerogel reads music from any folder on the card. Folder names can be anything.

## Format the card (FAT32 or exFAT)

Back up the card first. Formatting erases everything on it.

**Windows:** right-click the card in File Explorer, choose **Format**, set
File system to **exFAT** (or FAT32 for cards up to 32 GB), and click **Start**.

**macOS:** open Disk Utility, select the card, click **Erase**, and choose
**ExFAT** or **MS-DOS (FAT)** with a Master Boot Record scheme.

## Files Aerogel uses

The installer's **Set up the SD card** option copies these to the card:

| Path | Purpose | Size |
|---|---|---|
| `/.rechord/FONT12.BIN` | Font with Chinese, Japanese and Korean characters | about 1.5 MB |
| `/.rechord/FONT12-OFL.txt` | Font license | small |
| `/.rechord/INDEX.A`, `INDEX.B` | Library index, written by the player | grows with the library |
| `/.rechord/` settings and resume files | Written by the player | small |

Without `FONT12.BIN`, Aerogel uses its built-in Latin font. Titles in CJK
scripts then show as blanks.

## Music

Put music in any folder. A simple layout works well:

```
Music/
  Artist/
    Album/
      01 Track.flac
      cover.jpg
```

After copying, run **Refresh library** on the player.

## Album art

- Embedded JPEG covers (in FLAC and MP3 tags) are shown.
- Otherwise `cover.jpg` or `folder.jpg` in the album folder is used.
- PNG covers are not shown. Use JPEG.

## Speed and reliability tips

- Use a card reader instead of USB storage for large copies. USB storage runs at
  full speed.
- Do not remove the card while the player is writing its library index.
- Keep a copy of your music elsewhere. Cards wear out.
