/*
 * PillOS UART0 driver (RP2040 PL011) - GPIO0 = TX, GPIO1 = RX
 *
 * On a Pico, GPIO0/1 are the UART0 pins on the header (same wiring
 * MicroPython/Arduino use for their default serial on GP0/GP1).
 * TX: polling on TXFF. RX: interrupt + ring buffer (FIFO drained).
 * Baud divisor computed from clk_peri (= clk_sys after board_init).
 */
#include "uart.h"
#include "board.h"
#include "config.h"
#include "ringbuf.h"
#include "rp2040_regs.h"

static ringbuf_t rx_ring;
static uint8_t rx_storage[CONFIG_UART_RX_BUF_SIZE];

static void nvic_enable_irq(uint32_t irq, uint32_t prio)
{
    NVIC_IPR(irq) = (uint8_t)(prio << 4);
    NVIC_ISER(irq) |= (1u << (irq % 32u));
}

static void resets_deassert(uint32_t bit)
{
    RESETS_RESET &= ~bit;
    uint32_t n = 1000000u;
    while ((RESETS_DONE & bit) == 0u && n > 0u) {
        n--;
    }
}

void uart_init(uint32_t baud)
{
    ringbuf_init(&rx_ring, rx_storage, CONFIG_UART_RX_BUF_SIZE);

    resets_deassert(RESETS_UART0_BIT);

    /* GPIO0/GPIO1 -> UART0 function. */
    IO_BANK0_GPIO_CTRL(0) = GPIO_FUNCSEL_UART;
    IO_BANK0_GPIO_CTRL(1) = GPIO_FUNCSEL_UART;

    /* PL011 init: UART disabled while programming the divisor. */
    UART0_CR = 0;
    uint32_t clk = SystemCoreClock; /* clk_peri == clk_sys in our setup */
    uint32_t div64 = (clk * 64u + (8u * baud)) / (16u * baud);
    UART0_IBRD = div64 / 64u;
    UART0_FBRD = div64 % 64u;
    UART0_LCRH = UART_LCRH_WLEN8_FEN;   /* 8 bits, FIFO enabled, no parity */
    UART0_CR = UART_CR_UARTEN | UART_CR_TXE | UART_CR_RXE;
    UART0_IMSC |= UART_IMSC_RXIM;

    nvic_enable_irq(IRQ_UART0, 5);
}

void UART0_IRQHandler(void)
{
    UART0_ICR = 0x7FFu; /* clear stale flags, then drain the RX FIFO */
    while ((UART0_FR & UART_FR_RXFE) == 0u) {
        uint8_t byte = (uint8_t)(UART0_DR & 0xFFu);
        (void)ringbuf_push(&rx_ring, byte); /* drop on overrun, by design */
    }
}

void uart_putc(char c)
{
    while ((UART0_FR & UART_FR_TXFF) != 0u) {
        /* spin until TX FIFO has room */
    }
    UART0_DR = (uint32_t)(uint8_t)c;
}

void uart_puts(const char *s)
{
    while (*s != '\0') {
        uart_putc(*s++);
    }
}

int uart_getc_nowait(void)
{
    return ringbuf_pop(&rx_ring);
}

int uart_getc_blocking(void)
{
    int c;
    while ((c = uart_getc_nowait()) < 0) {
        /* spin */
    }
    return c;
}

uint32_t uart_rx_pending(void)
{
    return ringbuf_count(&rx_ring);
}

/* newlib write(): UART console. Expands \n to \r\n for terminals. */
int _write(int fd, const char *buf, int len)
{
    (void)fd;
    for (int i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            uart_putc('\r');
        }
        uart_putc(buf[i]);
    }
    return len;
}
