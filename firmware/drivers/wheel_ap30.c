/*
 * wheel_ap30.c — Hidizs AP30 volume wheel (ALPS quadrature encoder).
 *
 * Phase A = GPIO2.0, phase B = GPIO2.9, both plain inputs. Decoded like the
 * stock firmware (0x030534CC): a step on every change of A, direction from B
 * (A rising with B high, or A falling with B low = one way; the other two =
 * the other way). B changing while A is steady counts nothing.
 *
 * wheel_tick() runs from SysTick (1 kHz) — fast enough for a hand-turned
 * detent and cheap (one register read). A is debounced over two ticks.
 * The loop collects the steps with wheel_take().
 */
#include <stdint.h>

#include "wheel_ap30.h"

#define GRF_IOMUX(port, pin) \
    (*(volatile uint32_t *)(0x50010000u + (port) * 0x20u + ((pin) / 8u) * 4u))
#define GPIO2_DDR  (*(volatile uint32_t *)0x50030004u)
#define GPIO2_EXT  (*(volatile uint32_t *)0x50030050u)

#define PIN_A 0u
#define PIN_B 9u

static volatile int s_steps;   /* signed, + = WHEEL_UP_SIGN direction */
static unsigned s_a;           /* debounced A                          */
static unsigned s_a_cand;      /* candidate new A                      */
static unsigned s_a_count;

static void pin_gpio_input(unsigned pin)
{
    unsigned sh = (pin % 8u) * 2u;

    GRF_IOMUX(2u, pin) = (3u << (16u + sh));   /* write-enable, func 0 */
    GPIO2_DDR &= ~(1u << pin);
}

void wheel_init(void)
{
    pin_gpio_input(PIN_A);
    pin_gpio_input(PIN_B);
    s_a = (GPIO2_EXT >> PIN_A) & 1u;
    s_a_cand = s_a;
    s_a_count = 0;
    s_steps = 0;
}

void wheel_tick(void)
{
    uint32_t in = GPIO2_EXT;
    unsigned a = (in >> PIN_A) & 1u;
    unsigned b = (in >> PIN_B) & 1u;

    if (a == s_a) {
        s_a_count = 0;
        return;
    }
    if (a != s_a_cand) {
        s_a_cand = a;
        s_a_count = 1;
        return;
    }
    if (++s_a_count < 2u)
        return;
    s_a = a;
    s_a_count = 0;
    /* A changed: same level as B = stock "ip" counter, else "r3" counter. */
    if (a == b)
        s_steps += WHEEL_UP_SIGN;
    else
        s_steps -= WHEEL_UP_SIGN;
}

int wheel_take(void)
{
    int n;

    __asm__ volatile ("cpsid i" ::: "memory");
    n = s_steps;
    s_steps = 0;
    __asm__ volatile ("cpsie i" ::: "memory");
    return n;
}
