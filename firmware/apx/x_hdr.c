/* x_hdr.c -- the header at the start of aerogel.apx (see startup/apx.h).
 * crc is filled in by ap30/tools/build.sh. */
#include "startup/apx.h"

extern uint8_t _apx_load_end[], _apx_bss_end[];

__attribute__((section(".apx_hdr"), used))
const apx_hdr_t apx_header = {
    APX_MAGIC, (uint32_t)_apx_load_end, (uint32_t)_apx_bss_end, 0u
};
