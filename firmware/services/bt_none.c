/*
 * bt_none.c — Bluetooth disabled (boards without the Echo Mini's BT module).
 *
 * Linked instead of bt_link.c / bt_proto.c / bt_store.c when the board has
 * no supported Bluetooth module (BOARD=ap30). Same API, always OFF: the
 * Bluetooth screen shows "Off" and nothing touches the UART or BT pins.
 */
#include "bt_link.h"
#include "bt_proto.h"

static bt_proto_t s_off;   /* zeroed: state BT_STATE_OFF, no devices */

void bt_link_init(unsigned long now)                 { (void)now; s_off.connected = -1; s_off.target = -1; }
void bt_link_service(unsigned long now)              { (void)now; }
int  bt_link_enabled(void)                           { return 0; }
void bt_link_set_enabled(int on, unsigned long now)  { (void)on; (void)now; }
const bt_proto_t *bt_link_state(void)                { return &s_off; }
void bt_link_screen_opened(unsigned long now)        { (void)now; }
void bt_link_screen_closed(unsigned long now)        { (void)now; }
void bt_link_set_display(int on, unsigned long now)  { (void)on; (void)now; }
void bt_link_scan(unsigned long now)                 { (void)now; }
void bt_link_connect(int device, unsigned long now)  { (void)device; (void)now; }
void bt_link_disconnect(unsigned long now)           { (void)now; }
void bt_link_forget(int device, unsigned long now)   { (void)device; (void)now; }
void bt_link_power_off(void)                         { }
const char *bt_link_status_text(void)                { return "Not available"; }

int bt_proto_device_count(const bt_proto_t *bt)      { (void)bt; return 0; }
const bt_device_t *bt_proto_device(const bt_proto_t *bt, int index) { (void)bt; (void)index; return 0; }
const bt_device_t *bt_proto_connected(const bt_proto_t *bt) { (void)bt; return 0; }
int bt_proto_is_saved(const bt_proto_t *bt, int index) { (void)bt; (void)index; return 0; }
