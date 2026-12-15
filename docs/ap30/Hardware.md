# Hidizs AP30: hardware notes

These notes come from static analysis of the official firmware v1.7.8 and from
testing on the player. "Confirmed" means seen on the device. Everything else
is from analysis and may change.

| Area | Finding | Status |
|---|---|---|
| SoC | Rockchip RKnanoC/D, two Cortex-M3 cores (AP runs the UI, BB decodes audio) | static |
| Recovery | USB `2207:262D` (Rockchip maskrom), entered with D-pad RIGHT + POWER | confirmed |
| Storage | Raw NAND with a closed Rockchip flash layer, 480 MB Samsung part. Aerogel keeps its data on the SD card | confirmed |
| Firmware slots | Slot 1 at LBA 0 (57344 sectors), slot 2 at LBA 0xF800 | confirmed |
| Panel | JADARD JD9853, 240 x 320, rounded corners (about 40 px radius) | static |
| Panel bus | 8-bit 8080 via the SoC LCD controller | static |
| Keys | ADC resistor ladder, 8 keys | confirmed |
| Volume wheel | Quadrature encoder, polled; press is the power key | static |
| DAC | Cirrus Logic DAC over I2C (CS43198 per analysis; Aerogel's driver lives in `firmware/drivers/cs43131.c`) | static |
| Amplifier | Richtek RT6863 | user |

## Firmware image

- The image starts with a 0x200-byte header, then a module table.
- Module 0 is the resident module. It runs at `0x03050000`. Its data section
  runs at `0x03004000`.
- The boot ROM enters through the vector table at the start of the data section.
  Aerogel's build keeps that contract.
- Aerogel's module 0 code window is 0x38000 bytes, and must stay out of the
  ROM's workspace at `0x03081000`.

## Storage

The internal storage is not an eMMC. Aerogel stores its library, settings and
fonts on the microSD card, and the user's music lives there too.

## Audio

- The DAC supports 44.1 to 192 kHz, 16 and 24 bit.
- Core B decodes audio and feeds the DAC through I2S.
- Power-supply noise from a busy CPU can reach the amplifier. Aerogel lets the
  CPU sleep between USB packets and during DAC setup to reduce it.

## Maskrom and the firmware slot

The maskrom entry does not use firmware, so a broken firmware can always be
recovered by flashing from maskrom. This is why Aerogel's installer always
backs up first.
