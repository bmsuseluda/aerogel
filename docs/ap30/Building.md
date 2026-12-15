# Building Aerogel from source

You only need this if you want to change Aerogel or build it yourself. Users
who only install should use the release zip (see [Installation](Installation.md)).

## Toolchain (Windows)

1. Install [MSYS2](https://www.msys2.org) and open the **UCRT64** shell.
2. Install the packages:

   ```
   pacman -S --needed mingw-w64-ucrt-x86_64-toolchain make python
   pacman -S mingw-w64-ucrt-x86_64-arm-none-eabi-gcc
   ```

   If the Arm package name differs in your MSYS2 version, install the ARM GNU
   toolchain (`arm-none-eabi-gcc` and `arm-none-eabi-objcopy`) by any other
   means and put it on `PATH`.
3. Install Python 3.12 or later, with NumPy if you want to regenerate the DSD filters.

Linux and macOS work the same way with the `arm-none-eabi` toolchain installed.

## Build the firmware

From the repository root, in the UCRT64 shell:

```
PYTHON=/c/Python312/python.exe ap30/tools/build.sh
```

The output is `build/ap30/aerogel_ap30.bin` plus its `.sha256` file. The script
checks that the image is no larger than the 0x38000-byte code window and starts
with the correct vector table.

Clean the build with `ap30/tools/build.sh clean`.

## Build the font (optional)

`FONT12.BIN` is built from the Fusion Pixel 12px Mono BDF files:

```
python ap30/tools/font12_build.py fusion-pixel-12px-monospaced-latin.bdf FONT12.BIN
```

Use the CJK BDF files as needed. The font is under the SIL Open Font License 1.1
(`ap30/sd/FONT12-OFL.txt`).

## Regenerate the DSD filters (optional)

```
python ap30/tools/dsdfir.py
```

This rewrites `firmware/player/codecs/dsd_fir.inc`. It needs NumPy.

## Build the Windows release zip

1. Build `rkdeveloptool` from [rockchip-linux/rkdeveloptool](https://github.com/rockchip-linux/rkdeveloptool)
   and apply the Echo Mini fixes with `tools/patch-rkdeveloptool-echo-mini.sh`.
   Put `rkdeveloptool.exe` and its DLLs in one folder.
2. Set the environment and run:

   ```
   RKDEV_DIR=/path/to/rkdeveloptool FONT12=/path/to/FONT12.BIN VERSION=v0.1.0 \
       PYTHON=/c/Python312/python.exe ap30/tools/release.sh
   ```

The zip is written to `dist/aerogel-ap30-<version>.zip`, with its SHA-256 next to it.

## Installer tests

```
ap30/installer/Install-Aerogel.ps1 -Action Image -Bin build/ap30/aerogel_ap30.bin -Stock <path to HIFIYF18.IMG> -OutDir out
```

This builds the flash image without touching a player. Compare its SHA-256 with
an earlier build to see what changed.

## Layout

| Path | Contents |
|---|---|
| `firmware/` | Firmware source (ReChord base, Aerogel AP30 target) |
| `firmware/ui/screens/home_ap30.c` | AP30 home screen |
| `firmware/drivers/wheel_ap30.c` | AP30 volume wheel |
| `firmware/player/` | Players and codecs (Core B decodes) |
| `ap30/installer/` | Windows installer |
| `ap30/tools/` | Build, font and release scripts |
| `ap30/sd/` | SD card files and the font license |
| `docs/` | Documentation (`docs/ap30/` for the AP30) |

The Echo Mini (ReChord) build targets are unchanged. Build them as before with
the upstream instructions in [RECHORD-README.md](../RECHORD-README.md).
