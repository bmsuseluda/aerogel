#ifndef RECHORD_DRIVERS_WHEEL_AP30_H
#define RECHORD_DRIVERS_WHEEL_AP30_H

/* Which decoded direction is "volume up". Not traced in the stock firmware;
 * flip to -1 if turning the wheel the "up" way lowers the volume. */
#ifndef WHEEL_UP_SIGN
#define WHEEL_UP_SIGN 1
#endif

void wheel_init(void);   /* mux GPIO2.0/2.9 as inputs, latch phase A   */
void wheel_tick(void);   /* poll, from SysTick (1 kHz)                 */
int  wheel_take(void);   /* steps since last call, + = up              */

#endif
