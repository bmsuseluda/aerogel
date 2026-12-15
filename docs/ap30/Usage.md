# Using Aerogel

## Buttons

| Button | In lists | In Now Playing |
|---|---|---|
| D-pad Up / Down | Move | Short: volume. Hold Up: next track. Hold Down: previous track (or restart if past 3 s) |
| D-pad Right / **A** | Open / select | A: play / pause. Hold A: add to or remove from favourites |
| D-pad Left / **B** | Back | Back |
| **Select** | Jump to Now Playing | |
| **Start** | Menu | Menu |
| Volume wheel | Volume, everywhere (with an on-screen overlay) | Volume |
| Power | Short press: screen off / on. Hold: switch off | |

A setting (`hold_vol = seek` in `/.rechord/rechord.cfg`, also in Settings) makes holding Up/Down seek instead of skipping tracks.

## Home

| Row | |
|---|---|
| Now Playing | The current track, with art, format (e.g. `24/96`, `DSD64`), position, shuffle and repeat |
| Library | Artists, Albums, Genres, Years, Album Artists, Composers, All Songs |
| Files | Browse the SD card folders. Opening a track queues its folder |
| Settings | Sound, display, playback (resume, shuffle, repeat), DAC options |
| More | USB storage, **Refresh library**, System (index tools, diagnostics) |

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

- **Home → More → Refresh library**: use this after you copy music. It reads
  only new and changed files.
- **More → System → Rebuild index**: re-reads every file. Use it after
  updating Aerogel to a version with new formats, or if the library looks
  wrong.

## Resetting

Delete the `/.rechord` folder on the SD card to reset all settings and the
index. See [SD card](SD-Card.md#fallbacks).

## Log

Aerogel writes a short diagnostic log to `/.rechord/LOG` on the SD card.
If you report a bug, attaching it helps a lot. Get it through USB storage.
