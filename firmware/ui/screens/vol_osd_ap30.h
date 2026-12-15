/* vol_osd_ap30.h — AP30 volume overlay (see vol_osd_ap30.c). */
#ifndef RECHORD_VOL_OSD_AP30_H
#define RECHORD_VOL_OSD_AP30_H

void vol_osd_show(int db, unsigned now_ms);   /* (re)start the panel     */
void vol_osd_tick(unsigned now_ms);           /* expire it               */
void vol_osd_draw(void);                      /* ui_render overlay hook  */

#endif
