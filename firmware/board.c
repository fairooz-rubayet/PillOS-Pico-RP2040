/*
 * PillOS board support + newlib glue (RP2040, core 0)
 *
 * Clock path mirrors pico-sdk's default Pico setup, written directly
 * against registers (no SDK):
 *   XOSC 12 MHz -> clk_ref
 *   PLL_SYS: fbdiv 125, postdiv1 6, postdiv2 2 -> 125 MHz -> clk_sys
 *   clk_peri <- clk_sys (125 MHz) for UART0
 * All waits are bounded: if the crystal/PLL misbehave we keep the
 * bootrom's clocking and carry on slower, rather than hang.
 * Core 1 is never started (left parked by the bootrom by design here).
 */
#include "board.h"
#include "rp2040_regs.h"

#include <stddef.h>
#include <sys/stat.h>
#include <errno.h>

uint32_t SystemCoreClock = 12000000u;

#define LED_PIN 25u
#define WAIT_TIMEOUT 1000000u

static void wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t want)
{
    uint32_t n = WAIT_TIMEOUT;
    while (((*reg & mask) != want) && n > 0u) {
        n--;
    }
}

void board_led_write(int on)
{
    if (on) {
        SIO_GPIO_OUT_SET = (1u << LED_PIN);
    } else {
        SIO_GPIO_OUT_CLR = (1u << LED_PIN);
    }
}

void board_led_on(void)  { board_led_write(1); }
void board_led_off(void) { board_led_write(0); }
void board_led_toggle(void)
{
    SIO_GPIO_OUT_XOR = (1u << LED_PIN);
}

void board_reset(void)
{
    SCB->AIRCR = SCB_AIRCR_VECTKEY | SCB_AIRCR_SYSRESETREQ;
    for (;;) { /* watchdog reset lands us back in bootrom/boot2 */ }
}

void board_init(void)
{
    /* --- Release IO_BANK0 / PADS_BANK0 from reset ------------------- */
    RESETS_RESET &= ~(RESETS_IO_BANK0_BIT | RESETS_PADS_BANK0_BIT);
    wait_bits(&RESETS_DONE,
              RESETS_IO_BANK0_BIT | RESETS_PADS_BANK0_BIT,
              RESETS_IO_BANK0_BIT | RESETS_PADS_BANK0_BIT);

    /* --- LED GPIO25: SIO function, output on, LED off ---------------- */
    IO_BANK0_GPIO_CTRL(LED_PIN) = GPIO_FUNCSEL_SIO;
    SIO_GPIO_OUT_CLR = (1u << LED_PIN);
    SIO_GPIO_OE_SET = (1u << LED_PIN);

    /* --- XOSC: startup delay ~50k cycles, enable, wait stable -------- */
    XOSC_STARTUP = 0xC4u;
    XOSC_CTRL = XOSC_CTRL_ENABLE_VALUE;
    wait_bits(&XOSC_STATUS, XOSC_STATUS_STABLE, XOSC_STATUS_STABLE);

    /* --- clk_ref <- XOSC (SRC=2), wait for glitchless mux ------------ */
    CLOCKS_CLK_REF_CTRL = (CLOCKS_CLK_REF_CTRL & ~0x3u) |
                          CLOCKS_CLK_REF_CTRL_SRC_XOSC;
    wait_bits(&CLOCKS_CLK_REF_SELECTED, (1u << 2), (1u << 2));

    /* --- PLL_SYS: VCO = 12 MHz * 125 = 1500 MHz, /6/2 -> 125 MHz ----- */
    PLL_SYS_PWR |= PLL_PWR_PD_MASK;          /* ensure powered down    */
    PLL_SYS_CS = 1u;                          /* refdiv = 1             */
    PLL_SYS_FBDIV = 125u;
    PLL_SYS_PRIM = (6u << 16) | (2u << 12);   /* postdiv1=6 postdiv2=2  */
    PLL_SYS_PWR &= ~PLL_PWR_PD_MASK;          /* power up (DSM stays PD) */
    wait_bits(&PLL_SYS_CS, PLL_CS_LOCK, PLL_CS_LOCK);

    /* --- clk_sys: aux = PLL_SYS, then SRC = aux (glitchless) --------- */
    CLOCKS_CLK_SYS_CTRL = (CLOCKS_CLK_SYS_CTRL & ~0xE0u) |
                          CLOCKS_CLK_SYS_CTRL_AUXSRC_PLL_SYS;
    CLOCKS_CLK_SYS_CTRL |= CLOCKS_CLK_SYS_CTRL_SRC_AUX;
    wait_bits(&CLOCKS_CLK_SYS_SELECTED, (1u << 1), (1u << 1));
    SystemCoreClock = 125000000u;

    /* --- clk_peri <- clk_sys, enabled (UART clock) -------------------- */
    CLOCKS_CLK_PERI_CTRL = CLOCKS_CLK_PERI_CTRL_ENABLE; /* auxsrc 0 = clk_sys */
}

/* ------------------------------------------------------------------ */
/* Minimal newlib syscall stubs (printf over UART; _write in uart.c)  */
/* ------------------------------------------------------------------ */

extern char _ebss[];
extern char _estack[];

static char *heap_ptr;

void *_sbrk(int incr)
{
    if (heap_ptr == NULL) {
        heap_ptr = _ebss;
    }
    char *prev = heap_ptr;
    /* Keep at least 4 KiB of RAM free below the initial stack top. */
    uintptr_t limit = (uintptr_t)_estack - 4096u;
    if ((uintptr_t)(heap_ptr + incr) > limit) {
        return (void *)-1;
    }
    heap_ptr += incr;
    return prev;
}

int _close(int fd)               { (void)fd; return -1; }
int _fstat(int fd, struct stat *st)
{
    (void)fd;
    if (st == NULL) { errno = EINVAL; return -1; }
    st->st_mode = S_IFCHR;
    return 0;
}
int _isatty(int fd)              { (void)fd; return 1; }
int _lseek(int fd, int off, int whence)
{
    (void)fd; (void)off; (void)whence; return 0;
}
int _read(int fd, char *buf, int len)
{
    (void)fd; (void)buf; (void)len; errno = EIO; return -1;
}
int _kill(int pid, int sig)      { (void)pid; (void)sig; errno = EINVAL; return -1; }
int _getpid(void)                { return 1; }
void _exit(int status)           { (void)status; for (;;) { __asm volatile("wfi"); } }
