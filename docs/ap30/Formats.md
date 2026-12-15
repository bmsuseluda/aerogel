# Supported formats

## Summary

| Format | Extensions | Status |
|---|---|---|
| MP3 | `.mp3` | Supported |
| FLAC | `.flac` | Supported, 16 or 24 bit, up to 192 kHz |
| WAV (PCM) | `.wav` | Supported, 8, 16, 24 or 32 bit integer PCM |
| AIFF / AIFC | `.aif`, `.aiff`, `.aifc` | Uncompressed only. New in v33, needs more testing |
| DSD | `.dsf`, `.dff` | Supported, converted to PCM (see below) |
| ALAC | `.m4a` | **Not yet** |
| AAC | `.m4a`, `.aac` | **Not yet** |
| Ogg Vorbis | `.ogg` | **Not yet** |
| Opus | `.opus` | **Not yet** |

Files in formats marked "not yet" are not shown in the library, and cannot play.

## Sample rates and bit depth

- Up to **192 kHz** and **24 bit**. This is the DAC's limit.
- 352.8 kHz and 384 kHz PCM files do not play.
- Stereo is what Aerogel is tested with. Other channel counts are unverified.

## DSD

- DSF and DFF (DSD64, DSD128 and DSD256) are converted to PCM at 176.4 or 192 kHz,
  with 6 dB of headroom.
- There is no native DSD output and no DoP.
- DST-compressed DFF files are not supported.

## FLAC

- Blocks up to 16384 samples (every common encoder setting).
- Blocks of 32768 samples are refused.

## Album art

- JPEG only. Progressive JPEGs show with less detail.
- Embedded PNG covers are skipped. Put a `cover.jpg` next to the tracks instead.

## Tags

- Artist, album, album artist, composer, genre, year, track number and duration
  are read from the tags.
- Fields are limited in length. Very long tags are cut short in the library.

## Future codecs

ALAC, AAC, Ogg Vorbis and Opus need a loader and their own decoders. Aerogel
plans to load each decoder from the SD card when a track of that type starts,
because the decode processor has little code space. Opus is the largest and may
be the hardest to fit.
