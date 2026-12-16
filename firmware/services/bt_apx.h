/*
 * bt_apx.h -- AP30: the Bluetooth policy runs from aerogel.apx.
 *
 * The AP30's flashed code windows are full, so bt_link.c, bt_store.c,
 * bt_hw.c and the Bluetooth screen are linked into the SD-card extension
 * (startup/apx.h). Code in the flashed image must not call into it before the
 * file is loaded, so on the AP30 the implementation is renamed to btx_* and
 * services/bt_gate.c provides the public bt_link_* API: it forwards only when
 * apx_ok() and otherwise behaves like Bluetooth switched off.
 *
 * Files that are part of the extension define BT_APX_IMPL before including
 * bt_link.h. The protocol (bt_proto.c) stays in the flashed image.
 */
#ifndef AEROGEL_BT_APX_H
#define AEROGEL_BT_APX_H

#if defined(BOARD_AP30) && defined(BT_APX_IMPL)
#define bt_link_init          btx_link_init
#define bt_link_service       btx_link_service
#define bt_link_enabled       btx_link_enabled
#define bt_link_set_enabled   btx_link_set_enabled
#define bt_link_state         btx_link_state
#define bt_link_screen_opened btx_link_screen_opened
#define bt_link_screen_closed btx_link_screen_closed
#define bt_link_set_display   btx_link_set_display
#define bt_link_scan          btx_link_scan
#define bt_link_stop_scan     btx_link_stop_scan
#define bt_link_connect       btx_link_connect
#define bt_link_disconnect    btx_link_disconnect
#define bt_link_forget        btx_link_forget
#define bt_link_power_off     btx_link_power_off
#define bt_link_status_text   btx_link_status_text
#endif

#endif
