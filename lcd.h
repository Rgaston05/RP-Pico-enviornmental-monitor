#ifndef LCD_H
#define LCD_H

#include <stdint.h>

void lcd_init(void);
void lcd_clear(void);
void lcd_line(unsigned row, const char *s);

uint32_t lcd_gpio_faults(void);

#endif