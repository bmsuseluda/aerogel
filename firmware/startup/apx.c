/*
 * apx.c -- loader for /.rechord/aerogel.apx (see apx.h). Lives in the main
 * image; everything it loads lives in the FW_EXT RAM window.
 */
#include <string.h>

#include "apx.h"
#include "drivers/display.h"
#include "drivers/panel_io.h"
#include "services/fs.h"
#include "services/log.h"
#include "player/ovl_abi.h"

extern uint8_t _apx_start[], _apx_load_end[], _apx_bss_end[];

/* CRC of this build's aerogel.apx body: ap30/tools/build.sh patches the
 * value into aerogel_ap30.bin after the link. */
__attribute__((used)) const volatile uint32_t apx_expect_crc = 0u;

unsigned char g_apx_ok;

int apx_load(void)
{
    const apx_hdr_t *h = (const apx_hdr_t *)APX_BASE;
    uint32_t want = (uint32_t)(_apx_load_end - _apx_start);
    fs_file_t *f;
    long got;

    if (g_apx_ok)
        return 0;
    f = fs_open_read(APX_PATH);
    if (f == 0) {
        log_printf("apx: missing");
        return -1;
    }
    got = fs_read(f, (void *)APX_BASE, (long)want);
    fs_close(f);
    if (got != (long)want || h->magic != APX_MAGIC ||
        h->load_end != (uint32_t)_apx_load_end ||
        h->bss_end != (uint32_t)_apx_bss_end || h->crc != apx_expect_crc ||
        ovl_crc32((const uint8_t *)APX_BASE + sizeof *h,
                  want - (uint32_t)sizeof *h) != apx_expect_crc) {
        log_printf("apx: wrong file (%ld of %lu bytes)", got, (unsigned long)want);
        return -2;
    }
    memset(_apx_load_end, 0, (size_t)(_apx_bss_end - _apx_load_end));
    g_apx_ok = 1;
    log_printf("apx: loaded %lu bytes", (unsigned long)want);
    return 0;
}

void apx_missing(void)
{
    display_clear(0x0000u);
    display_draw_text(16, 80, "Needs the SD card files", 0xFFFFu, 0x0000u);
    display_draw_text(16, 104, "Run the installer:", 0x8410u, 0x0000u);
    display_draw_text(16, 124, "Set up the SD card", 0x8410u, 0x0000u);
    display_flush_rows(0, DISPLAY_H - 1);
    while (keys_power() || keys_adc() < 950)
        panel_io_delay_ms(5);
    while (!keys_power() && keys_adc() >= 950)
        panel_io_delay_ms(5);
    while (keys_power() || keys_adc() < 950)
        panel_io_delay_ms(5);
}
