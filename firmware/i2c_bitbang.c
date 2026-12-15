/*
 * PillOS bit-banged I2C (RP2040) - GPIO2 = SCL, GPIO3 = SDA
 * (Pico header pins GP2/GP3, also the default I2C0 pair on Pico.)
 *
 * Open-drain via pads: pad OD=1 makes the output open-drain, so the
 * SIO output value alone steers the line (1 = released -> pull-up,
 * 0 = driven low) with OE permanently on. Reads come from SIO GPIO_IN.
 * Change pins here if your OLED is wired elsewhere.
 */
#include "i2c_bitbang.h"
#include "rp2040_regs.h"

#define SCL_PIN 2u
#define SDA_PIN 3u

static void scl_low(void)  { SIO_GPIO_OUT_CLR = (1u << SCL_PIN); }
static void scl_high(void) { SIO_GPIO_OUT_SET = (1u << SCL_PIN); }
static void sda_low(void)  { SIO_GPIO_OUT_CLR = (1u << SDA_PIN); }
static void sda_high(void) { SIO_GPIO_OUT_SET = (1u << SDA_PIN); }

static void i2c_delay(void)
{
    volatile uint32_t n = 40u;
    while (n > 0u) {
        n--;
    }
}

void i2c_init(void)
{
    IO_BANK0_GPIO_CTRL(SCL_PIN) = GPIO_FUNCSEL_SIO;
    IO_BANK0_GPIO_CTRL(SDA_PIN) = GPIO_FUNCSEL_SIO;

    /* Pads: open-drain output, input enabled, pull-up on, pull-down off. */
    PADS_BANK0_GPIO(SCL_PIN) = PADS_OD_BIT | PADS_IE_BIT | PADS_PUE_BIT;
    PADS_BANK0_GPIO(SDA_PIN) = PADS_OD_BIT | PADS_IE_BIT | PADS_PUE_BIT;

    SIO_GPIO_OUT_SET = (1u << SCL_PIN) | (1u << SDA_PIN);
    SIO_GPIO_OE_SET = (1u << SCL_PIN) | (1u << SDA_PIN);
    i2c_delay();
}

void i2c_start(void)
{
    sda_high();
    scl_high();
    i2c_delay();
    sda_low();
    i2c_delay();
    scl_low();
}

void i2c_stop(void)
{
    sda_low();
    scl_high();
    i2c_delay();
    sda_high();
    i2c_delay();
}

/* Clock out one byte MSB-first, then read the ACK bit. 1 = ACKed. */
int i2c_write_byte(uint8_t byte)
{
    for (int i = 7; i >= 0; i--) {
        if ((byte & (uint8_t)(1u << (uint32_t)i)) != 0u) {
            sda_high();
        } else {
            sda_low();
        }
        i2c_delay();
        scl_high();
        i2c_delay();
        scl_low();
    }
    sda_high();
    i2c_delay();
    scl_high();
    i2c_delay();
    int ack = ((SIO_GPIO_IN & (1u << SDA_PIN)) == 0u) ? 1 : 0;
    scl_low();
    return ack;
}

int i2c_write(const uint8_t *data, uint32_t len)
{
    i2c_start();
    int ok = 1;
    for (uint32_t i = 0; i < len; i++) {
        if (!i2c_write_byte(data[i])) {
            ok = 0;
            break;
        }
    }
    i2c_stop();
    return ok;
}
