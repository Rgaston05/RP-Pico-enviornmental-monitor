#ifndef I2C_H
#define I2C_H
#include <stdint.h>
#include <stdbool.h>
bool i2c_transfer(uint8_t addr,const uint8_t *w,unsigned nw,uint8_t *r,unsigned nr);
bool i2c_read_reg(uint8_t addr,uint8_t reg,uint8_t *d,unsigned n);
bool i2c_write_reg(uint8_t addr,uint8_t reg,uint8_t v);
#endif