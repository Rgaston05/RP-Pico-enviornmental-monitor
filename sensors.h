#ifndef SENSORS_H
#define SENSORS_H
#include <stdint.h>
#define SENSOR_ERROR INT32_MIN
void bme280_init(void);
void bh1750_init(void);
int32_t bme280_read_temperature(void); /* tenths Celsius; refresh sample */
int32_t bme280_read_humidity(void); /* tenths percent */
int32_t bme280_read_pressure(void); /* Pa */
int32_t bh1750_read_light(void); /* lux */
#endif