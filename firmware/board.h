/*
 * PillOS board support - Raspberry Pi Pico (RP2040, core 0 only)
 *   - XOSC 12 MHz -> PLL_SYS -> clk_sys 125 MHz (Pico standard)
 *   - GPIO25 onboard LED (active-high)
 *   - newlib syscall stubs (_sbrk etc.)
 */
#ifndef PILLOS_BOARD_H
#define PILLOS_BOARD_H

#include <stdint.h>

/* Core clock in Hz after board_init(): 125 MHz (or 12 MHz XOSC direct
 * if the PLL failed to lock - boot still proceeds, just slower). */
extern uint32_t SystemCoreClock;

/* Deassert IO/PADS resets, start XOSC, PLL to 125 MHz, switch
 * clk_ref/clk_sys/clk_peri, configure the GPIO25 LED. */
void board_init(void);

/* GPIO25 LED helpers (Pico onboard LED, active-high). */
void board_led_on(void);
void board_led_off(void);
void board_led_toggle(void);
void board_led_write(int on);

/* Reboot via SCB AIRCR SYSRESETREQ (watchdog reset on RP2040). */
void board_reset(void);

#endif /* PILLOS_BOARD_H */
