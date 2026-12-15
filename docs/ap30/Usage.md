# Using Aerogel

## Buttons

| Button | In lists | In Now Playing |
|---|---|---|
| D-pad Up / Down | Move | Short: volume. Hold Up: next track. Hold Down: previous track (or restart if past 3 s) |
| D-pad Right / **A** | Open / select | A: play / pause. Hold A: add to or remove from favourites |
| D-pad Left / **B** | Back | Back |
| **Select** | Jump to Now Playing | |
| **Start** | Quick settings | Quick settings |
| Volume wheel | Volume, everywhere (with an on-screen overlay) | Volume |
| Power | Short press: screen off / on. Hold: switch off | |

A setting (`hold_vol = seek` in `/.rechord/rechord.cfg`, also in Settings) makes holding Up/Down seek instead of skipping tracks.

## Home

| Row | |
|---|---|
| Now Playing | The current track, with art, format (e.g. `24/96`, `DSD64`), position, shuffle and repeat |
| Library | All Songs, Playlists, Albums, Artists, Genres, Years, Album Artists, Composers, Favourites, Recently / Most played |
| Files | Browse the SD card folders. Opening a track queues its folder |
| Settings | Sound, display, playback (resume, shuffle, repeat), DAC options |
| Games | Game Boy games from the `Games` folder on the SD card (see below) |

## Quick settings (Start)

Start opens a short menu for whatever is on screen. "The track" is the one
selected in Files or a Library song list, otherwise the one playing (its name
is the last row).

| Item | |
|---|---|
| Favourite | on / off for the track (also: hold A in a song list or Now Playing) |
| Add to playlist | pick a playlist, or **+ New playlist** |
| Remove from playlist, Move up, Move down | when a playlist's track list is open |
| Rename playlist | when a playlist, or its track list, is selected |
| Delete playlist | when **Library → Playlists** is open |
| Shuffle, Repeat | |
| Queue | the tracks queued now; A jumps to one |

## Playlists

**Library → Playlists** lists the `.m3u` / `.m3u8` files in the `Playlists`
folder of the card; A opens one, and A on a track plays the playlist from
there. **+ New playlist** opens a keyboard to name the playlist (it suggests
`Playlist 1`, `Playlist 2`, …) and saves it as `<name>.m3u8`.

On the keyboard the D-pad moves, A types the key, and B deletes a letter
(B on an empty name cancels). The bottom row has **aA** (letter case),
**Space**, **Del** and **Done**. **Rename playlist** (Quick settings) changes
the name shown on the player; it is stored as a `#PLAYLIST:` line inside the
file, so the file name on the card stays the same.

- Import: copy M3U / M3U8 playlists from a computer into `Playlists`.
  Paths may be relative to the playlist (`../Music/Album/01.flac`) or
  absolute (`E:\Music\...`, `/Music/...`); the drive letter is ignored.
  A playlist opened in **Files** plays too.
- Tracks the player adds are written relative to the playlist, so the files
  also work in computer players.
- Up to 1024 tracks play from one playlist.
- **Delete playlist** empties the file and hides it; delete the empty file
  on a computer if you want it gone.

## Games (Game Boy)

Put Game Boy ROMs (`.gb`, also black-and-white compatible `.gbc`) in a folder
named `Games` at the top of the SD card, then **Home → Games** and pick one.
The decoder file `.rechord/codecs/gb.bin` must be on the card too.

| AP30 button | Game Boy |
|---|---|
| D-pad | D-pad |
| A / B | A / B |
| Start / Select | Start / Select |
| Power | Pause menu |

- **Pause menu:** Resume, Save checkpoint, Load checkpoint, Save and quit,
  Quit without saving, Restart game (asks first; restarting or quitting
  without saving loses only the progress since your last save).
- **Checkpoints:** up to 5 per game, each the whole game at that moment.
  A new one replaces the oldest. When you open a game that has some, you
  can **Continue** the newest, pick one from **Checkpoints** (A loads,
  Select deletes), or **Start game** from the title screen.
- Plugging in a USB cable mid-game saves a checkpoint, leaves the game and
  shows the USB prompt.
- The game's own save (for example SAVE in Pokémon's menu) is kept too,
  2 s after the game writes it and again when you quit.
- Saves live in `.rechord/` on the card (`gb-<number>.sav` for the game's
  own save, `.st1`-`.st5` for checkpoints), so the `Games` folder lists only
  games.
- Music stops while a game runs. There is no game sound yet.
- Only one button is read at a time (the buttons share one ADC line), so
  "hold Right and press A" sees only Right.
- Game Boy Color-only games do not run.

## USB

When you plug a USB cable into a running player, it asks:

- **USB DAC**: the AP30 becomes a USB sound card (UAC2, up to 24-bit/192 kHz).
  Windows 10/11, macOS and Linux need no driver. On the PC, pick the output
  called **"Aerogel USB DAC"**. The wheel still controls volume. Unplug or
  hold Power to leave.
- **USB storage**: the SD card shows up as a drive on the PC. Eject it in
  the OS before you unplug.
- **Charge only**: charges, nothing else.

USB DAC starts muted and fades in, and it mutes itself after about 0.3 s of
silence, so starting and stopping streams doesn't click.

## Library maintenance

- The library updates by itself after a USB storage session in which the PC
  wrote to the card. It reads only new and changed files; Power stops it.
- **Settings → System → Update index**: the same, by hand (for example after
  copying music with a card reader).
- **Settings → System → Rebuild index**: re-reads every file. Use it after
  updating Aerogel to a version with new formats, or if the library looks
  wrong.

## Resetting

Delete the `/.rechord` folder on the SD card to reset all settings and the
index. See [SD card](SD-Card.md#fallbacks).

## Log

Aerogel writes a short diagnostic log to `/.rechord/LOG` on the SD card.
If you report a bug, attaching it helps a lot. Get it through USB storage.
