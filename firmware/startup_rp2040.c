/*
 * PillOS startup for RP2040 (Raspberry Pi Pico, core 0)
 *
 * Flash layout (built by tools/build.py):
 *   0x10000000  boot2 (256 B, checksummed by tools/make_uf2.py)
 *   0x10000100  this vector table + application (XIP, runs from flash)
 * The bootrom runs boot2, which sets up QSPI XIP then vectors here
 * (VTOR=0x10000100, MSP/vector[1] loaded). Reset_Handler re-asserts
 * VTOR so debugger boots without boot2 also land correctly.
 * Core 1 is intentionally never started in this port.
 */
#include <stdint.h>
#include "rp2040_regs.h"

extern uint32_t _sidata[];
extern uint32_t _sdata[];
extern uint32_t _edata[];
extern uint32_t _sbss[];
extern uint32_t _ebss[];
extern uint32_t _estack[];

int main(void);

void Reset_Handler(void)
{
    SCB->VTOR = 0x10000100u; /* our vector table at flash+0x100 */

    uint32_t *src = _sidata;
    uint32_t *dst = _sdata;
    while (dst < _edata) {
        *dst++ = *src++;
    }

    dst = _sbss;
    while (dst < _ebss) {
        *dst++ = 0u;
    }

    main();

    for (;;) {
        /* main() is not supposed to return (scheduler runs forever). */
    }
}

static void fault_puts(const char *s)
{
    /* Best effort: only works once UART0 has been initialised. */
    while (*s != '\0') {
        uint32_t spin = 100000u;
        while ((UART0_FR & UART_FR_TXFF) != 0u && spin > 0u) {
            spin--;
        }
        UART0_DR = (uint32_t)(uint8_t)*s;
        s++;
    }
}

void Default_Handler(void)
{
    fault_puts("\r\n!! PillOS fault (unhandled interrupt) - rebooting\r\n");
    for (volatile uint32_t i = 0; i < 2000000u; i++) {
        __asm volatile("");
    }
    SCB->AIRCR = SCB_AIRCR_VECTKEY | SCB_AIRCR_SYSRESETREQ;
    for (;;) {
        __asm volatile("wfi");
    }
}

/* Handlers provided by other modules. */
extern void PendSV_Handler(void);
extern void SysTick_Handler(void);
extern void UART0_IRQHandler(void);

#define WEAK_HANDLER(name) \
    __attribute__((weak, alias("Default_Handler"))) void name(void)

WEAK_HANDLER(NMI_Handler);
WEAK_HANDLER(HardFault_Handler);
WEAK_HANDLER(SVC_Handler);
WEAK_HANDLER(DebugMon_Handler);

/* Vector table: core 16 + IRQ0..31 (RP2040 core-0 map; UART0 = IRQ20). */
__attribute__((section(".isr_vector"), used))
const void *vector_table[] = {
    &_estack,                          /* 0  initial MSP */
    (const void *)Reset_Handler,       /* 1  Reset */
    (const void *)NMI_Handler,         /* 2  NMI */
    (const void *)HardFault_Handler,   /* 3  HardFault */
    0, 0, 0, 0, 0, 0, 0,               /* 4-10 (M0+ has no fault regs here) */
    (const void *)SVC_Handler,         /* 11 SVCall */
    (const void *)DebugMon_Handler,    /* 12 DebugMon */
    0,                                 /* 13 reserved */
    (const void *)PendSV_Handler,      /* 14 PendSV */
    (const void *)SysTick_Handler,     /* 15 SysTick */
    /* IRQ0..19 unused by PillOS */
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler,
    /* IRQ20 UART0 -> uart.c */
    (const void *)UART0_IRQHandler,
    /* IRQ21..31 unused */
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler, (const void *)Default_Handler,
    (const void *)Default_Handler,
};
