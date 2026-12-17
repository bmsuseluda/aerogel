# Formats

Aerogel plays 44.1, 48, 88.2, 96, 176.4 and 192 kHz at 16 to 32 bits
(192 kHz is the RKnanoD's I2S limit; the Cirrus CS43198 DAC itself accepts
32 to 384 kHz). Every decoder outputs PCM at the file's own rate, with no
resampling. Lower rates such as 22.05 or 32 kHz are untested.

## Supported

| Format | Extensions | Details |
|---|---|---|
| **MP3** | `.mp3` | MPEG-1/2 Layer III, CBR and VBR, ID3v2.3/2.4 tags, embedded JPEG art |
| **FLAC** | `.flac` | 16/24-bit, up to 192 kHz, block size up to 16384, Vorbis comments, embedded JPEG art, ReplayGain tags |
| **WAV** | `.wav` | PCM 8 (unsigned) / 16 / 24 / 32-bit, including `WAVE_FORMAT_EXTENSIBLE`. No tags read (listed by file name) |
| **AIFF** | `.aiff`, `.aif` | Big-endian PCM 8/16/24/32-bit. AIFC with `NONE` or `sowt` (uncompressed). ID3 tags in the `ID3 ` chunk |
| **DSD** | `.dsf`, `.dff` | DSD64, DSD128 and DSD256, converted to PCM (see below). ID3 tags and art (DSF metadata block, DFF `ID3 ` chunk) |
| **ALAC** | `.m4a` | Apple Lossless, 16/20/24-bit, mono or stereo, up to 192 kHz, bit-exact. iTunes-style tags. Decoder from the SD card (see below) |
| **AAC** | `.m4a` | AAC-LC, mono or stereo, any bit rate. Gapless (iTunes / ffmpeg edit list). iTunes-style tags. Decoder from the SD card |
| **Ogg Vorbis** | `.ogg`, `.oga` | Mono or stereo, quality up to about q9 (q10 at 44.1 kHz needs more memory than the decode core has and is refused). Vorbis comments, ReplayGain. Decoder from the SD card |
| **Opus** | `.opus`, or Opus in `.ogg` | Mono or stereo (mapping family 0), output at 48 kHz, pre-skip and end trim honoured, header gain applied. Vorbis comments, ReplayGain. Decoder from the SD card |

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

### Decoders on the SD card

Core B, the decode core, has about 80 KB for code. MP3, FLAC, WAV, AIFF and
DSD are built in; ALAC, AAC, Vorbis and Opus are separate decoder images
(overlays) in `/.rechord/codecs/` on the SD card:

| File | Format | Based on |
|---|---|---|
| `alac.bin` | ALAC | Apple's open-source ALAC decoder (Apache-2.0) |
| `aac.bin` | AAC-LC | FAAD2, fixed point (GPL-2.0-or-later) |
| `vorbis.bin` | Vorbis | Tremor, Xiph.Org's integer decoder (BSD) |
| `opus.bin` | Opus | libopus 1.5.2, fixed point (BSD) |
| `mp3.bin` | MP3 | libmad 0.15.1b, fixed point (GPL-2.0-or-later) |

MP3 is special: Core B also has a built-in MP3 decoder (minimp3), but it uses
floating point and Core B has no FPU, so it runs slower than real time and
44.1 kHz MP3s stutter. When `mp3.bin` is on the card the player uses it
instead; without it, MP3 falls back to the built-in decoder.

When a track needs one, the player copies it from the card into Core B's
decode buffer (it is checked with a CRC first). If the file is missing or
damaged, that track shows an error and the others still play. The installer's
**3. Set up the SD card** step copies the folder; you can also copy
`sd/.rechord/codecs/` from the release zip by hand.

Limits of these formats:

- no album art yet (put a `cover.jpg` in the folder);
- gapless between two tracks of the **same** format; changing between two of
  these formats (for example AAC to Opus) has a short gap while the other
  decoder loads;
- embedded cover art in Vorbis files is skipped on the decode core, so large
  pictures do not use up memory.

## Not supported

| Format | Extensions | Status |
|---|---|---|
| HE-AAC (AAC+, v1/v2) | `.m4a` | Not supported (no SBR/PS decoder). Refused |
| Raw AAC (ADTS) | `.aac` | Not supported. Remux to `.m4a` (for example `ffmpeg -i in.aac -c copy out.m4a`) |
| Multichannel ALAC/AAC/Vorbis/Opus | | Mono and stereo only |
| DST-compressed DFF | `.dff` | Not planned |
| WavPack, APE, MQA, WMA | | Not planned |
| PCM above 192 kHz | any | Not possible: the RKnanoD's I2S stops at 192 kHz |
| Float WAV/AIFF | `.wav`, `.aif` | Not supported. Convert to 24-bit integer |

Files with unsupported extensions are hidden from the library. Opening one
from **Files** shows an error and does no harm.

## Tags

Title, artist, album, album artist, composer, genre, year, track number and
duration are read when the library is indexed:

- FLAC, Ogg Vorbis, Opus: Vorbis comments;
- ALAC, AAC (`.m4a`): iTunes-style `ilst` atoms;
- MP3, DSF, DFF, AIFF: ID3v2.3 and 2.4 (UTF-8, UTF-16, Latin-1). ID3v1 and ID3v2.2 are ignored;
- WAV: no tags yet.

A file without tags is listed by its file name.

## Gapless

Gapless playback works between tracks with the same sample rate, bit depth
and channel count. When the format changes, for example from a 96 kHz track
to a 44.1 kHz track, there is a short pause while the DAC switches clock.
