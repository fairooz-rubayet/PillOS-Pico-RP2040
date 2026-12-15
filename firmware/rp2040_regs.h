/*
 * PillOS - minimal RP2040 register map (bare metal, no pico-sdk)
 *
 * Offsets verified against the RP2040 datasheet / pico-sdk register
 * headers (CLOCKS, XOSC, PLL, SIO, RESETS, IO_BANK0, PADS_BANK0).
 * NOTE the M0+ SCB difference: the priority registers start at 0x18
 * (SHP0/SHP1), one word earlier than on Cortex-M3/M4.
 */
#ifndef PILLOS_RP2040_REGS_H
#define PILLOS_RP2040_REGS_H

#include <stdint.h>

/* --- Cortex-M0+ core ------------------------------------------------------- */
#define SCB_BASE     0xE000ED00u
#define NVIC_BASE    0xE000E100u
#define SYSTICK_BASE 0xE000E010u

typedef struct {
    volatile uint32_t CPUID;   /* 0x00 */
    volatile uint32_t ICSR;    /* 0x04 */
    volatile uint32_t VTOR;    /* 0x08 */
    volatile uint32_t AIRCR;   /* 0x0C */
    volatile uint32_t SCR;     /* 0x10 */
    volatile uint32_t CCR;     /* 0x14 */
    volatile uint32_t SHP0;    /* 0x18: byte2=PendSV, byte3=SysTick prio */
    volatile uint32_t SHP1;    /* 0x1C */
} SCB_Type;
#define SCB ((SCB_Type *)SCB_BASE)

/* Same bit layout as M3/M4's SHPR2 word, one word earlier on M0+. */
#define SCB_SHP_WORD (*(volatile uint32_t *)(SCB_BASE + 0x18u))

#define SCB_ICSR_PENDSVSET      (1u << 28)
#define SCB_AIRCR_VECTKEY       (0x05FAu << 16)
#define SCB_AIRCR_SYSRESETREQ   (1u << 2)

typedef struct {
    volatile uint32_t CTRL;
    volatile uint32_t LOAD;
    volatile uint32_t VAL;
    volatile uint32_t CALIB;
} SysTick_Type;
#define SYSTICK ((SysTick_Type *)SYSTICK_BASE)

#define SYSTICK_CTRL_ENABLE     (1u << 0)
#define SYSTICK_CTRL_TICKINT    (1u << 1)
#define SYSTICK_CTRL_CLKSOURCE  (1u << 2)

#define NVIC_ISER(irq)      (*(volatile uint32_t *)(NVIC_BASE + 0x00u + ((uint32_t)(irq) / 32u) * 4u))
#define NVIC_IPR(irq)       (*(volatile uint8_t  *)(NVIC_BASE + 0x300u + (uint32_t)(irq)))

#define IRQ_UART0 20

/* --- Peripheral bases ------------------------------------------------------- */
#define CLOCKS_BASE   0x40008000u
#define XOSC_BASE     0x40024000u
#define PLL_SYS_BASE  0x40028000u
#define RESETS_BASE   0x4000C000u
#define IO_BANK0_BASE 0x40014000u
#define PADS_BANK0_BASE 0x4001C000u
#define SIO_BASE      0xD0000000u   /* core-0 local alias */
#define UART0_BASE    0x40034000u
#define XIP_BASE      0x10000000u

/* --- CLOCKS --------------------------------------------------------------- */
#define CLOCKS_CLK_REF_CTRL     (*(volatile uint32_t *)(CLOCKS_BASE + 0x30u))
#define CLOCKS_CLK_REF_SELECTED (*(volatile uint32_t *)(CLOCKS_BASE + 0x38u))
#define CLOCKS_CLK_SYS_CTRL     (*(volatile uint32_t *)(CLOCKS_BASE + 0x3Cu))
#define CLOCKS_CLK_SYS_SELECTED (*(volatile uint32_t *)(CLOCKS_BASE + 0x44u))
#define CLOCKS_CLK_PERI_CTRL    (*(volatile uint32_t *)(CLOCKS_BASE + 0x48u))

#define CLOCKS_CLK_REF_CTRL_SRC_XOSC (2u << 0)
#define CLOCKS_CLK_SYS_CTRL_AUXSRC_PLL_SYS (0u << 5)
#define CLOCKS_CLK_SYS_CTRL_SRC_AUX  (1u << 0)
#define CLOCKS_CLK_PERI_CTRL_ENABLE  (1u << 11)

/* --- XOSC ------------------------------------------------------------------- */
#define XOSC_CTRL    (*(volatile uint32_t *)(XOSC_BASE + 0x00u))
#define XOSC_STATUS  (*(volatile uint32_t *)(XOSC_BASE + 0x04u))
#define XOSC_STARTUP (*(volatile uint32_t *)(XOSC_BASE + 0x0Cu))
#define XOSC_CTRL_ENABLE_VALUE ((0xFABu << 12) | 0xAA0u)
#define XOSC_STATUS_STABLE     (1u << 31)

/* --- PLL_SYS ------------------------------------------------------------------ */
#define PLL_SYS_CS    (*(volatile uint32_t *)(PLL_SYS_BASE + 0x00u))
#define PLL_SYS_PWR   (*(volatile uint32_t *)(PLL_SYS_BASE + 0x04u))
#define PLL_SYS_FBDIV (*(volatile uint32_t *)(PLL_SYS_BASE + 0x08u))
#define PLL_SYS_PRIM  (*(volatile uint32_t *)(PLL_SYS_BASE + 0x0Cu))
#define PLL_CS_LOCK   (1u << 31)
#define PLL_PWR_PD_MASK ((1u << 0) | (1u << 3) | (1u << 5))  /* PD|POSTDIVPD|VCOPD */

/* --- RESETS ------------------------------------------------------------------- */
#define RESETS_RESET (*(volatile uint32_t *)(RESETS_BASE + 0x00u))
#define RESETS_DONE  (*(volatile uint32_t *)(RESETS_BASE + 0x08u))
#define RESETS_IO_BANK0_BIT   (1u << 5)
#define RESETS_PADS_BANK0_BIT (1u << 8)
#define RESETS_UART0_BIT      (1u << 22)

/* --- IO_BANK0 / PADS_BANK0 / SIO ---------------------------------------------- */
#define IO_BANK0_GPIO_CTRL(pin) (*(volatile uint32_t *)(IO_BANK0_BASE + 0x04u + (uint32_t)(pin) * 8u))
#define GPIO_FUNCSEL_UART 2u
#define GPIO_FUNCSEL_SIO  5u

#define PADS_BANK0_GPIO(pin) (*(volatile uint32_t *)(PADS_BANK0_BASE + 0x04u + (uint32_t)(pin) * 4u))
#define PADS_OD_BIT  (1u << 7)
#define PADS_IE_BIT  (1u << 6)
#define PADS_PUE_BIT (1u << 3)
#define PADS_PDE_BIT (1u << 2)

#define SIO_GPIO_IN     (*(volatile uint32_t *)(SIO_BASE + 0x04u))
#define SIO_GPIO_OUT    (*(volatile uint32_t *)(SIO_BASE + 0x10u))
#define SIO_GPIO_OUT_SET (*(volatile uint32_t *)(SIO_BASE + 0x14u))
#define SIO_GPIO_OUT_CLR (*(volatile uint32_t *)(SIO_BASE + 0x18u))
#define SIO_GPIO_OUT_XOR (*(volatile uint32_t *)(SIO_BASE + 0x1Cu))
#define SIO_GPIO_OE_SET  (*(volatile uint32_t *)(SIO_BASE + 0x24u))

/* --- UART0 (PL011) ------------------------------------------------------------- */
#define UART0_DR   (*(volatile uint32_t *)(UART0_BASE + 0x00u))
#define UART0_FR   (*(volatile uint32_t *)(UART0_BASE + 0x18u))
#define UART0_IBRD (*(volatile uint32_t *)(UART0_BASE + 0x24u))
#define UART0_FBRD (*(volatile uint32_t *)(UART0_BASE + 0x28u))
#define UART0_LCRH (*(volatile uint32_t *)(UART0_BASE + 0x2Cu))
#define UART0_CR   (*(volatile uint32_t *)(UART0_BASE + 0x30u))
#define UART0_IMSC (*(volatile uint32_t *)(UART0_BASE + 0x38u))
#define UART0_ICR  (*(volatile uint32_t *)(UART0_BASE + 0x44u))

#define UART_FR_TXFF (1u << 5)
#define UART_FR_RXFE (1u << 4)
#define UART_LCRH_WLEN8_FEN ((3u << 5) | (1u << 4))
#define UART_CR_UARTEN (1u << 0)
#define UART_CR_TXE    (1u << 8)
#define UART_CR_RXE    (1u << 9)
#define UART_IMSC_RXIM (1u << 4)

#endif /* PILLOS_RP2040_REGS_H */
