#include <stdint.h>
#include "lcd.h"

/* Hardware base addresses */
#define SIO 0xD0000000u
#define IO  0x40014000u
#define PAD 0x4001C000u
#define ST  0xE000E010u

/* LCD GPIO assignments */
#define RS (1u << 16)
#define E  (1u << 17)
#define D4 (1u << 22)
#define D5 (1u << 19)
#define D6 (1u << 20)
#define D7 (1u << 21)

#define DATA (D4 | D5 | D6 | D7)
#define ALL  (RS | E | DATA)

/* Actual GPIO assignments */
static const unsigned lcd_pins[] = {
    16, 17, 22, 19, 20, 21
};

static uint32_t faults;

/* Register access */
static inline void wr(uint32_t a, uint32_t v)
{
    *(volatile uint32_t *)(uintptr_t)a = v;
}

static inline uint32_t rd(uint32_t a)
{
    return *(volatile uint32_t *)(uintptr_t)a;
}

/* Microsecond delay at 125 MHz */
static void wait_us(uint32_t us)
{
    wr(ST, 0);
    wr(ST + 4, 125u * us - 1u);
    wr(ST + 8, 0);
    wr(ST, 5);

    while (!(rd(ST) & (1u << 16)))
    {
    }

    wr(ST, 0);
}

/* Preserve compatibility with main.s diagnostic */
uint32_t lcd_gpio_faults(void)
{
    uint32_t result = faults & (RS | E | D5 | D6 | D7);

    if (faults & D4)
        result |= (1u << 18);

    return result;
}

/* Verify GPIO electrical states */
static void check(uint32_t expected)
{
    faults |= (rd(SIO + 4) ^ expected) & ALL;
}

/* Initialize LCD GPIO pins */
static void init_pins(void)
{
    faults = 0;

    wr(SIO + 0x28, ALL);
    wr(SIO + 0x18, ALL);

    for (unsigned i = 0; i < 6; i++)
    {
        unsigned p = lcd_pins[i];

        /* Select SIO function */
        wr(IO + 4 + 8 * p, 5);

        /* Input enabled, output permitted */
        wr(PAD + 4 + 4 * p, 0x52);
    }

    /* Enable GPIO outputs */
    wr(SIO + 0x24, ALL);

    wait_us(5);
    check(0);

    /* Independently test each GPIO */
    for (unsigned i = 0; i < 6; i++)
    {
        uint32_t bit = 1u << lcd_pins[i];

        wr(SIO + 0x14, bit);
        wait_us(5);
        check(bit);

        wr(SIO + 0x18, bit);
        wait_us(5);
        check(0);
    }
}

/* Transmit four bits */
static void nibble(unsigned value, unsigned data)
{
    uint32_t pattern = 0;

    /* Map each data bit independently */
    if (value & 0x01) pattern |= D4;
    if (value & 0x02) pattern |= D5;
    if (value & 0x04) pattern |= D6;
    if (value & 0x08) pattern |= D7;

    if (data)
        pattern |= RS;

    /* Establish data with E LOW */
    wr(SIO + 0x18, ALL);
    wr(SIO + 0x14, pattern);

    wait_us(5);
    check(pattern);

    /* Enable HIGH */
    wr(SIO + 0x14, E);
    wait_us(5);
    check(pattern | E);

    /* Enable LOW */
    wr(SIO + 0x18, E);
    wait_us(5);
    check(pattern);

    wait_us(100);
}

/* Transmit eight bits */
static void byte(unsigned value, unsigned data)
{
    nibble(value >> 4, data);
    nibble(value & 0x0F, data);
}

/* Transmit LCD instruction */
static void command(unsigned value)
{
    byte(value, 0);

    if (value == 1 || value == 2)
        wait_us(3000);
}

/* Initialize LCD controller */
void lcd_init(void)
{
    init_pins();

    /* Power stabilization */
    for (unsigned i = 0; i < 3; i++)
        wait_us(100000);

    /* Four-bit initialization */
    nibble(3, 0);
    wait_us(5000);

    nibble(3, 0);
    wait_us(5000);

    nibble(3, 0);
    wait_us(5000);

    nibble(2, 0);
    wait_us(5000);

    command(0x28);
    command(0x08);
    command(0x01);
    command(0x06);
    command(0x0C);
}

/* Clear LCD */
void lcd_clear(void)
{
    command(0x01);
}

/* Display text */
void lcd_line(unsigned row, const char *s)
{
    command(row ? 0xC0 : 0x80);

    for (unsigned i = 0; i < 16; i++)
    {
        unsigned char c = (unsigned char)*s;

        if (c)
            ++s;

        byte(c ? c : ' ', 1);
    }
}
