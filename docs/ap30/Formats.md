# Formats

The DAC (Cirrus CS43198) accepts 44.1, 48, 88.2, 96, 176.4 and 192 kHz at
16 to 32 bits. Every decoder outputs PCM at the file's own rate, with no
resampling. Lower rates such as 22.05 or 32 kHz are untested.

## Supported

| Format | Extensions | Details |
|---|---|---|
| **MP3** | `.mp3` | MPEG-1/2 Layer III, CBR and VBR, ID3v2.3/2.4 tags, embedded JPEG art |
| **FLAC** | `.flac` | 16/24-bit, up to 192 kHz, block size up to 16384, Vorbis comments, embedded JPEG art, ReplayGain tags |
| **WAV** | `.wav` | PCM 8 (unsigned) / 16 / 24 / 32-bit, including `WAVE_FORMAT_EXTENSIBLE`. No tags read (listed by file name) |
| **AIFF** | `.aiff`, `.aif` | Big-endian PCM 8/16/24/32-bit. AIFC with `NONE` or `sowt` (uncompressed). ID3 tags in the `ID3 ` chunk |
| **DSD** | `.dsf`, `.dff` | DSD64, DSD128 and DSD256, converted to PCM (see below). ID3 tags and art (DSF metadata block, DFF `ID3 ` chunk) |

### How DSD is played

The AP30's DAC is driven over I²S in PCM mode, so Aerogel converts DSD to PCM
on the decode core:

| Source | Output | Filter |
|---|---|---|
| DSD64 (2.8224 MHz) | 176.4 kHz / 24-bit | 192-tap Kaiser FIR, cut-off 70 kHz |
| DSD128 (5.6448 MHz) | 176.4 kHz / 24-bit | 320 taps, 80 kHz |
| DSD256 (11.2896 MHz) | 176.4 kHz / 24-bit | 512 taps, 92 kHz |

The 48 kHz-family rates (DSD64×48k and so on) produce 192 kHz. The
passband is flat to 20 kHz, and alias products are below -80 dB. Levels are
reduced by 6 dB, the usual DSD headroom, so that 0 dB DSD peaks don't clip.
Now Playing shows "DSD64", "DSD128" or "DSD256".

## Not supported (yet)

| Format | Extensions | Status |
|---|---|---|
| ALAC | `.m4a` | Planned. Needs an MP4 demuxer and a codec loader on Core B |
| AAC | `.m4a`, `.aac` | Planned, same work as ALAC |
| Ogg Vorbis | `.ogg` | Planned |
| Opus | `.opus` | Planned |
| DST-compressed DFF | `.dff` | Not planned |
| WavPack, APE, MQA, WMA | | Not planned |
| PCM above 192 kHz | any | Not possible: the DAC's limit is 192 kHz |
| Float WAV/AIFF | `.wav`, `.aif` | Not supported. Convert to 24-bit integer |

Files with unsupported extensions are hidden from the library. Opening one
from **Files** shows an error and does no harm.

### Why ALAC, AAC, Vorbis and Opus are missing

Core B, the decode core, has about 80 KB for code. MP3, FLAC, WAV, AIFF and
DSD fill most of it. The next step is to load each codec from the SD card
into Core B only when it is needed (an overlay). That, plus an MP4/M4A
container parser, is the work in progress. The
[issue tracker](https://github.com/mime-r/aerogel/issues) has the status.

## Tags

Title, artist, album, album artist, composer, genre, year, track number and
duration are read when the library is indexed:

- FLAC: Vorbis comments;
- MP3, DSF, DFF, AIFF: ID3v2.3 and 2.4 (UTF-8, UTF-16, Latin-1). ID3v1 and ID3v2.2 are ignored;
- WAV: no tags yet.

A file without tags is listed by its file name.

## Gapless

Gapless playback works between tracks with the same sample rate, bit depth
and channel count. When the format changes, for example from a 96 kHz track
to a 44.1 kHz track, there is a short pause while the DAC switches clock.
