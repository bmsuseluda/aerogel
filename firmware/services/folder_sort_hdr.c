/* folder_sort_hdr.c -- the header at the start of sort.ovl (AP30 only, see
 * folder_sort.h). The same layout as aerogel.apx's; crc is filled in by
 * ap30/tools/build.sh. The code has no data or bss, so both ends match. */
#include "startup/apx.h"
#include "folder_sort.h"

extern uint8_t _ovl_sort_end[];

__attribute__((section(".ovl_sort_hdr"), used))
const apx_hdr_t fsort_ovl_header = {
    FSORT_OVL_MAGIC, (uint32_t)_ovl_sort_end, (uint32_t)_ovl_sort_end, 0u
};
