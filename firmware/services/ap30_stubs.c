/*
 * ap30_stubs.c — features not available on the Hidizs AP30 build yet.
 *
 * Linked instead of fw_update.c and usb_dac_rknanoc.c/usb_dac_sink.c when
 * BOARD=ap30, to fit the AP30's smaller resident code window (0x03081000)
 * and because both depend on hardware the port has not mapped:
 *   - firmware update writes the Echo Mini's internal flash layout; the
 *     AP30 is flashed through maskrom (ap30/tools/flash.ps1) for now
 *   - USB DAC needs the AP30 audio path (CS43198), port stage 3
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

int usb_dac_run(int (*user_exit)(void), usb_dac_diag_t *diag)
{
    (void)user_exit;
    if (diag)
        diag->exit = USB_EXIT_IO;
    return USB_EXIT_IO;
}
