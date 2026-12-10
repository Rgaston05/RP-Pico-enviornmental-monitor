#include <stdint.h>
#include <stdbool.h>
#include "i2c.h"
#include "lcd.h"
#include "env_monitor.h"

/* Hardware register access */
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))

#define I(o)   REG(0x40044000u + (o))
#define SIO(o) REG(0xD0000000u + (o))

#define GPIO8_CTRL REG(0x40014044u)
#define GPIO9_CTRL REG(0x4001404Cu)

#define GPIO8_PAD REG(0x4001C024u)
#define GPIO9_PAD REG(0x4001C028u)

#define SDA (1u << 8)
#define SCL (1u << 9)
#define BUS (SDA | SCL)

#define TIMEOUT 2000000u

/* Diagnostic information */
static uint32_t abort_source;
static const char *failure_stage;

/* Wait for a register bit */
static bool wait_reg(unsigned off,
                     uint32_t mask,
                     bool set)
{
    for (uint32_t i = 0; i < TIMEOUT; i++)
    {
        if (!!(I(off) & mask) == set)
            return true;
    }

    return false;
}

/* Disable I2C0 */
static bool recover(void)
{
    I(0x6C) = 0;

    if (!wait_reg(0x9C, 1, false))
        return false;

    /* Clear pending interrupts */
    (void)I(0x40);

    return true;
}

/* Configure target address */
static bool target(uint8_t addr)
{
    if (!recover())
    {
        failure_stage = "DISABLE TIMEOUT";
        return false;
    }

    I(0x04) = addr;
    I(0x6C) = 1;

    if (!wait_reg(0x9C, 1, true))
    {
        failure_stage = "ENABLE TIMEOUT";
        return false;
    }

    return true;
}

/* Monitor transaction progress */
static bool event(unsigned off, uint32_t mask)
{
    for (uint32_t i = 0; i < TIMEOUT; i++)
    {
        /* Check TX_ABRT */
        if (I(0x34) & (1u << 6))
        {
            /* Save abort reason BEFORE clearing */
            abort_source = I(0x80);

            failure_stage = "TX ABORT";

            return false;
        }

        if (I(off) & mask)
            return true;
    }

    return false;
}

/* I2C write/read transaction */

/* Software I2C: open-drain GPIO control */

static void bb_low(uint32_t pin)
{
    SIO(0x24) = pin;
}

static void bb_release(uint32_t pin)
{
    SIO(0x28) = pin;
}

static bool bb_clock_high(void)
{
    bb_release(SCL);

    for (unsigned i = 0; i < 50; i++)
    {
        if (SIO(0x04) & SCL)
        {
            delay_ms(1);
            return true;
        }

        delay_ms(1);
    }

    failure_stage = "SCL TIMEOUT";
    return false;
}

static bool bb_start(void)
{
    bb_release(SDA);
    delay_ms(1);

    if (!bb_clock_high())
        return false;

    if (!(SIO(0x04) & SDA))
    {
        failure_stage = "SDA HELD LOW";
        return false;
    }

    bb_low(SDA);
    delay_ms(1);

    bb_low(SCL);
    return true;
}

static bool bb_stop(void)
{
    bb_low(SCL);
    bb_low(SDA);
    delay_ms(1);

    if (!bb_clock_high())
        return false;

    bb_release(SDA);
    delay_ms(1);

    return (SIO(0x04) & BUS) == BUS;
}

/* Transmit one byte and check ACK */
static bool bb_write(uint8_t value)
{
    for (unsigned i = 0; i < 8; i++)
    {
        if (value & 0x80)
            bb_release(SDA);
        else
            bb_low(SDA);

        delay_ms(1);

        if (!bb_clock_high())
            return false;

        bb_low(SCL);
        value <<= 1;
    }

    /* Release SDA for sensor acknowledgment */
    bb_release(SDA);
    delay_ms(1);

    if (!bb_clock_high())
        return false;

    bool ack = !(SIO(0x04) & SDA);

    bb_low(SCL);

    if (!ack)
        failure_stage = "NO ACK";

    return ack;
}

/* Receive one byte */
static bool bb_read(uint8_t *value, bool ack)
{
    uint8_t result = 0;

    bb_release(SDA);

    for (unsigned i = 0; i < 8; i++)
    {
        delay_ms(1);

        if (!bb_clock_high())
            return false;

        result <<= 1;

        if (SIO(0x04) & SDA)
            result |= 1;

        bb_low(SCL);
    }

    if (ack)
        bb_low(SDA);
    else
        bb_release(SDA);

    delay_ms(1);

    if (!bb_clock_high())
        return false;

    bb_low(SCL);
    bb_release(SDA);

    *value = result;
    return true;
}

/* Replacement I2C transaction function */
bool i2c_transfer(uint8_t addr,
                  const uint8_t *w,
                  unsigned nw,
                  uint8_t *r,
                  unsigned nr)
{
    abort_source = 0;
    failure_stage = "BUS ERROR";

    if (!nw && !nr)
        return false;

    /* Disable hardware I2C0 */
    I(0x6C) = 0;

    /* Configure open-drain GPIO operation */
    SIO(0x28) = BUS;
    SIO(0x18) = BUS;

    GPIO8_CTRL = 5;
    GPIO9_CTRL = 5;

    GPIO8_PAD = 0x5A;
    GPIO9_PAD = 0x5A;

    if (!bb_start())
        goto fail;

    /* Write transaction */
    if (nw)
    {
        if (!bb_write(addr << 1))
            goto fail;

        for (unsigned i = 0; i < nw; i++)
        {
            if (!bb_write(w[i]))
                goto fail;
        }
    }

    /* Read transaction */
    if (nr)
    {
        if (nw && !bb_start())
            goto fail;

        if (!bb_write((addr << 1) | 1))
            goto fail;

        for (unsigned i = 0; i < nr; i++)
        {
            if (!bb_read(&r[i], i + 1 < nr))
                goto fail;
        }
    }

    if (!bb_stop())
    {
        failure_stage = "STOP FAILED";
        goto fail;
    }

    return true;

fail:
    bb_stop();
    bb_release(BUS);
    return false;
}
bool i2c_read_reg(uint8_t addr,
                  uint8_t reg,
                  uint8_t *data,
                  unsigned n)
{
    return i2c_transfer(addr, &reg, 1, data, n);
}

/*bool i2c_write_reg(uint8_t addr,
                   uint8_t reg,
                   uint8_t value)
{
    uint8_t buffer[2];

    buffer[0] = reg;
    buffer[1] = value;

    return i2c_transfer(addr, buffer, 2, 0, 0);
} */
/* Write sensor register */
bool i2c_write_reg(uint8_t a,
                   uint8_t reg,
                   uint8_t v)
{
    uint8_t b[2];

    b[0] = reg;
    b[1] = v;

    return i2c_transfer(a, b, 2, 0, 0);
}

/* =========================================
   INDEPENDENT GPIO ELECTRICAL TEST
   ========================================= */

static const char *gpio_test(void)
{
    const char *result = "GPIO TEST PASS";

    /* Disable I2C peripheral */
    if (!recover())
        return "DISABLE TIMEOUT";

    /* Disable SIO outputs */
    SIO(0x28) = BUS;

    /* Set output latches LOW */
    SIO(0x18) = BUS;

    /* Assign pins temporarily to SIO */
    GPIO8_CTRL = 5;
    GPIO9_CTRL = 5;

    /* Enable inputs and weak pull-ups */
    GPIO8_PAD = 0x5A;
    GPIO9_PAD = 0x5A;

    delay_ms(2);

    /* Verify both pins are HIGH */
    if (!(SIO(0x04) & SDA))
    {
        result = "GP8 STUCK LOW";
        goto restore;
    }

    if (!(SIO(0x04) & SCL))
    {
        result = "GP9 STUCK LOW";
        goto restore;
    }

    /* Drive SDA LOW using output enable */
    SIO(0x24) = SDA;

    delay_ms(2);

    if (SIO(0x04) & SDA)
    {
        result = "GP8 LOW FAIL";
        goto restore;
    }

    if (!(SIO(0x04) & SCL))
    {
        result = "LINES COUPLED";
        goto restore;
    }

    /* Release SDA */
    SIO(0x28) = SDA;

    delay_ms(2);

    if (!(SIO(0x04) & SDA))
    {
        result = "GP8 HIGH FAIL";
        goto restore;
    }

    /* Drive SCL LOW */
    SIO(0x24) = SCL;

    delay_ms(2);

    if (SIO(0x04) & SCL)
    {
        result = "GP9 LOW FAIL";
        goto restore;
    }

    if (!(SIO(0x04) & SDA))
    {
        result = "LINES COUPLED";
        goto restore;
    }

    /* Release SCL */
    SIO(0x28) = SCL;

    delay_ms(2);

    if (!(SIO(0x04) & SCL))
    {
        result = "GP9 HIGH FAIL";
        goto restore;
    }

restore:

    /* Release both GPIO outputs */
    SIO(0x28) = BUS;

    /* Restore I2C0 pin functions */
    GPIO8_CTRL = 3;
    GPIO9_CTRL = 3;

    return result;
}

/* =========================================
   DISPLAY HARDWARE ERROR
   ========================================= */

static void display_abort(void)
{
    static char output[] = "ABRT: 00000000";
    static const char hex[] = "0123456789ABCDEF";

    uint32_t value = abort_source;

    if (value == 0)
    {
        lcd_line(1, failure_stage);
        return;
    }

    for (int i = 13; i >= 6; i--)
    {
        output[i] = hex[value & 0xF];
        value >>= 4;
    }

    lcd_line(1, output);
}

/* =========================================
   BH1750 DIAGNOSTIC
   ========================================= */

void i2c_diagnostic(void)
{
    uint8_t cmd = 0x10;
    uint8_t data[2];
    uint8_t addr;

    static char output[] = "LUX: 00000";

    const char *gpio_result = gpio_test();

    lcd_line(0, "I2C GPIO TEST");
    lcd_line(1, gpio_result);

    delay_ms(3000);

    while (1)
    {
        /* Test BH1750 address 0x23 */
        addr = 0x23;

        lcd_line(0, "TEST ADDR 0x23");
        lcd_line(1, "PLEASE WAIT");

        if (!i2c_transfer(addr, &cmd, 1, 0, 0))
        {
            lcd_line(0, "ADDR 23 FAILED");
            display_abort();

            delay_ms(3000);

            /* Test alternative address */
            addr = 0x5C;

            lcd_line(0, "TEST ADDR 0x5C");

            if (!i2c_transfer(addr, &cmd, 1, 0, 0))
            {
                lcd_line(0, "ADDR 5C FAILED");
                display_abort();

                delay_ms(3000);

                continue;
            }
        }

        lcd_line(0, "BH1750 CONNECTED");
        lcd_line(1, "READING LIGHT");

        delay_ms(200);

        /* Read light measurement */
        if (!i2c_transfer(addr, 0, 0, data, 2))
        {
            lcd_line(0, "READ FAILED");
            display_abort();

            delay_ms(3000);

            continue;
        }

        uint32_t lux =
            (((uint32_t)data[0] << 8) | data[1])
            * 5u / 6u;

        /* Format measurement */
        for (int i = 9; i >= 5; i--)
        {
            output[i] = '0' + (lux % 10);
            lux /= 10;
        }

        lcd_line(0, "BH1750 WORKING");
        lcd_line(1, output);

        delay_ms(3000);
    }
}