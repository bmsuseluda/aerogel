/*
 * ap30_stubs.c — features not available on the Hidizs AP30 build yet.
 *
 * Linked instead of fw_update.c when BOARD=ap30: firmware update writes the
 * Echo Mini's internal flash layout; the AP30 is flashed over its boot
 * loader's USB (Rockusb) mode by ap30/installer/Install-Aerogel.ps1 for now.
 */
#include "fw_update.h"
#include "drivers/usb_dac.h"
#include "drivers/usb_msc.h"

int fw_update_find(uint32_t vol_lba, fw_image_t *img, fwu_progress_t progress)
{
    (void)vol_lba; (void)progress;
    img->name[0] = 0;
    return FWU_NONE;
}

int fw_update_install(const fw_image_t *img, fwu_progress_t progress)
{
    (void)img; (void)progress;
    return FWU_EWRITE;
}

int fw_update_retire(const fw_image_t *img)
{
    (void)img;
    return 0;
}

/* USB DAC is real on the AP30 since v17 (usb_dac_rknanoc.c). */
