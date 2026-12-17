# Aerogel changelog

## v1.3.0, 2026-12-17

Update with the installer: **1. Install or update Aerogel**, then let it
finish **Set up the SD card** (it copies the new `codecs/png.bin`). After
updating, run **Settings → System → Rebuild index** once while nothing plays
so every PNG cover is prepared.

### New

- **PNG album covers.** Covers stored as PNG (embedded in FLAC, MP3, DSF or
  DFF, or a `cover.png` / `folder.png` in the album folder) now show. The
  player has no memory to spare for a PNG decoder, so the decode core decodes
  each PNG cover once, while playback is paused or stopped or while the
  library is indexed, and keeps the result in `.rechord/ARTCACHE` (about
  3 MB, created by the player). After that the cover shows straight away,
  like a JPEG.
  - The first time a track with a new PNG cover plays, its cover appears
    when you pause. Pressing play then continues from the same spot.
  - Rebuild index (or the automatic update after USB) prepares PNG covers
    ahead of time when nothing is playing.
  - Large covers take a few seconds, once per album.
- **Covers in older MP3 tags.** Pictures in ID3v2.2 tags (PIC frames) are
  now found, JPEG or PNG.

### Known issues

- PNG covers are stretched to a square, where JPEG covers are cropped to
  the centre. This only shows on covers that are far from square.
- Covers inside M4A, Ogg, Opus and WAV files are not read; use a
  `cover.jpg` in the album folder.
- With roughly 4,900 or more tracks, the index update after USB reads every
  file again instead of only the new ones.
- Pairing a new Bluetooth device works most reliably if you turn Bluetooth
  off, put the device in pairing mode, wait about 10 s, turn Bluetooth on and
  search.

## v1.2.2, 2026-12-16

Stable release: everything in the v1.2.1 test below, plus the index fix.
Update with the installer: **1. Install or update Aerogel**, then let it
finish **Set up the SD card**. After updating, run **Settings → System →
Rebuild index** once so older MP3s get their tags.

### Fixed

- **"Failed, previous index kept" after copying files over USB.** With
  roughly 4,900 or more tracks, the automatic index update that runs after
  you eject the player wrote its data into the wrong place in memory, then
  failed (a manual Rebuild index was never affected). This also explains
  index crashes and hangs on large libraries. The update now finishes.
- Index failures now leave more detail in `.rechord/LOG` (lines starting with
  `idx:`), so a report shows where it stopped.
- The log notes the first line it lost when it overflows.

### Known issues

- With roughly 4,900 or more tracks, the index update after USB reads every
  file again (about 3.5 minutes for 6,000 tracks) instead of only the new
  ones.
- Album art is JPEG only: embedded PNG covers do not show. Use a JPEG cover
  or a `cover.jpg` in the album folder.
- Pairing a new Bluetooth device works most reliably if you turn Bluetooth
  off, put the device in pairing mode, wait about 10 s, turn Bluetooth on and
  search.

## v1.2.1 (test release), 2026-12-16

A test release: please report anything that is off. Update the same way as
v1.2.0 (**1. Install or update Aerogel**, then **Set up the SD card**). After
updating, run **Settings → System → Rebuild index** once so older MP3s get
their tags.

### Fixed

- **Older MP3s no longer show "Undefined" album and artist.** Files tagged
  with ID3v2.2 (common in older rips) are now read. Run Rebuild index once.
- **Hebrew text shows** in file, folder and tag names, right to left, instead
  of `?`. The letters come with the updated `FONT12.BIN` from **Set up the SD
  card**.
- **Bluetooth: the volume wheel works in Louder.** Louder used to send a
  fixed full level; now both levels follow the wheel, Louder higher at every
  position.
- **Adding to a playlist copied from a PC** no longer fails when the file has
  to grow (exFAT cards).
- When an index update fails, the screen shows an error code and the log
  (`.rechord/LOG`) records it, so reports can say what went wrong.

### Known issues

- Album art is JPEG only: embedded PNG covers do not show. Use a JPEG cover
  or a `cover.jpg` in the album folder.
- Pairing a new Bluetooth device works most reliably if you turn Bluetooth
  off, put the device in pairing mode, wait about 10 s, turn Bluetooth on and
  search.

## v1.2.0, 2026-12-16

Update with the installer: **1. Install or update Aerogel**, then let it
finish **Set up the SD card**. The firmware and `aerogel.apx` must come from
the same release, or the player shows "Needs the SD card files".

### New

- **Bluetooth audio** (Settings → Bluetooth). Send music to headphones,
  speakers and car stereos (SBC):
  - Search, pair, and keep up to 16 saved devices. Hold A on one to forget it.
  - Saved devices reconnect by themselves, each tried in turn. A car that
    connects on its own is saved too.
  - After 5 minutes with nothing connected the module switches off to save
    power. Pressing play switches it back on, so the car reconnects when you
    press play.
  - **Bluetooth level** (Settings → Playback): Standard follows the volume
    wheel, Louder sends full line level for quiet car stereos and speakers.
  - Headphone and car buttons control playback.
- **Bookmarks** for audiobooks and long recordings:
  - While a track plays: Start → **Add bookmark** saves the track and time.
  - Each book gets its own file in `Bookmarks` on the SD card, named after
    the track's folder.
  - **Library → Bookmarks** lists the books. Opening a bookmark plays from
    the saved time and carries on into the next chapter.
  - Remove bookmarks, rename or delete books from Quick settings.
  - **Settings → Playback → Bookmarks** turns the feature off.
- **Artists open their albums first** (Artists and Album Artists), with
  **All songs** at the top of the list.
- **Charging icon** in the status bar while USB power is in.

### Fixed

- **Updating the index after USB storage is much faster.** Each folder was
  re-read from the start for every file in it, so a folder with hundreds or
  thousands of files (a Game Boy ROM collection, say) took minutes and
  looked stuck.
- The index screen no longer leaves old text behind ("32 files..." over
  "scanning...", stacked file names).
- On the keyboard, **B now cancels** without saving (naming or renaming a
  playlist or book). Use **Del** on the bottom row to delete a letter.
- A quick press of another key while one is held (Down, then A) is no longer
  dropped.
- In the small font, `#`, `+` and `-` no longer touch the next character.

## v1.1.0, 2026-12-15

- **Supports AP30 stock firmware v1.8.3.** The installer now accepts
  `HIFIYF23.IMG` (v1.8.3) as well as `HIFIYF18.IMG` (v1.7.8). It reads the
  player, picks the file that matches it, and installs over that version.
  Players updated to v1.8.3 no longer need to go back to v1.7.8 first.
- **Restore stock firmware** puts back the version Aerogel was installed
  over (v1.7.8 or v1.8.3). The full rewrite asks which version when it finds
  both files.
- The firmware and SD card files are the same as v1.0.0. A player already
  on Aerogel v1.0.0 has nothing new to install.

## v1.0.0 (stable), 2026-12-15

First stable release. Update with the installer: **1. Install or update
Aerogel**, then let it finish **Set up the SD card**. The firmware and the
SD card files must come from the same release.

### New

- **More formats:** ALAC, AAC-LC, Ogg Vorbis and Opus. Their decoders are
  loaded from the SD card (`/.rechord/codecs/`).
- **Smooth MP3:** a fixed-point MP3 decoder (libmad) is loaded from the SD
  card. The built-in decoder stuttered on 44.1 kHz files.
- **Game Boy games** (Home → Games, Peanut-GB emulator):
  - Put `.gb` ROMs in `Games` on the card.
  - Battery saves are kept on the SD card.
  - Each game has 5 checkpoints, which you can load and delete.
  - The Power key opens a pause menu: Resume, Save checkpoint, Load
    checkpoint, Save and quit, Quit without saving, Restart game. Quitting
    without saving and restarting ask you to confirm.
  - Plugging in USB during a game saves a checkpoint and opens the USB
    screen.
- **Playlists** (Library → Playlists):
  - Create, name and rename playlists with an on-screen keyboard.
  - Add, remove and reorder tracks, and delete playlists.
  - Import M3U / M3U8 playlists from a PC. Relative and absolute paths,
    drive letters and `file://` URLs all work.
  - `.m3u` files also play from Files.
- **Favourites now save.** Hold A in Now Playing, where the status line
  shows "Favourite", or use Quick settings. They are listed in
  Library → Favourites.
- **Quick settings** on the Start key: Favourite, Add to playlist, the
  playlist edits, Shuffle, Repeat and Queue, for the track you are on.
- **Next / previous** now work for tracks opened from Files.
- **Features loaded from the SD card:** Library, playlists, Quick settings
  and games load from `/.rechord/aerogel.apx`. This keeps room free in the
  player's memory.
- **Installer:** the SD card step is now required. It creates the `Music`,
  `Playlists` and `Games` folders, and copies the decoders and
  `aerogel.apx`.

### Changed

- On Home, Games replaces More. Library tools moved to
  Settings → System (Update index, Rebuild index). The index also updates
  by itself after USB storage.
- In Now Playing, A plays or pauses when you let go, so holding A for a
  favourite no longer pauses the track.
- The battery gauge now reaches 100%, with a new charge curve and averaged
  readings.
- Games: text on the game screens is centred correctly, and `.sav` files
  are hidden in the Games list.

### Fixed

- Game buttons (A, B, Select, Start) sometimes needed two presses.
- Leaving a game powered the player off. It now returns to Home.
- Loading the newest checkpoint from a game's start menu started a new game.
- Add to playlist did nothing when many screens were open.
- With the mono theme, pop-up messages and the keyboard cursor were
  invisible.

## v0.1.0 (experimental), 2026-12-15

First public build: AP30 firmware target, Windows installer and docs.
