

/*
 * Environmental monitoring display interface.
 *
 * Arguments:
 * temperature: Temperature measurement
 * humidity:    Relative humidity
 * pressure:    Atmospheric pressure
 * light:       Ambient light intensity
 */
 #include <stdint.h>
#include <stdbool.h>
#include "env_monitor.h"
#include "lcd.h"
#include "sensors.h"
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define CTRL 0xe000e010u
void delay_ms(uint32_t ms) {
    while(ms--) {
        REG(CTRL)=0; REG(CTRL+4)=125000u-1; REG(CTRL+8)=0;
        REG(CTRL)=5; while(!(REG(CTRL)&(1u<<16))){} REG(CTRL)=0;
    }
}
static char *put(char *p,const char *s){while(*s)*p++=*s++;return p;}
static char *num(char *p,unsigned v){char b[10];unsigned n=0;do{b[n++]=(char)('0'+v%10);v/=10;}while(v);while(n)*p++=b[--n];return p;}
static char *decimal(char *p,int v){if(v<0){*p++='-';v=-v;}p=num(p,(unsigned)v/10);*p++='.';*p++=(char)('0'+v%10);return p;}
void display_environment_data(int32_t t,int32_t h,int32_t p,int32_t l){
    char a[24],b[24],*q=a,*r=b;
    if(t==SENSOR_ERROR||h==SENSOR_ERROR||p==SENSOR_ERROR){q=put(q,"BME280 error");r=put(r,"P:--");}
    else {q=put(q,"T:");q=decimal(q,t);q=put(q,"C H");q=decimal(q,h);q=put(q,"%");r=put(r,"P:");r=num(r,(unsigned)(p+50)/100);}
    if(l==SENSOR_ERROR)r=put(r," L:ERR");else{r=put(r," L:");r=num(r,(unsigned)l);r=put(r,"lx");}
    *q=0;*r=0;lcd_line(0,a);lcd_line(1,b);
}
/*
 * Convert the RP2040 internal temperature
 * sensor ADC measurement into Celsius.
 */

void display_chip_temperature(uint32_t raw)
{
    raw &= 0xFFFu;

    /* Convert ADC measurement into voltage */
    double voltage = raw * (3.3 / 4096.0);

    /* RP2040 temperature conversion formula */
    double temperature =
        27.0 - ((voltage - 0.706) / 0.001721);

    /* Convert temperature to tenths of a degree */
    int32_t temp10 = (int32_t)(
        temperature * 10.0 +
        (temperature >= 0 ? 0.5 : -0.5)
    );

    static char output[] = "Temp: +000.0 C";

    if (temp10 < 0)
    {
        output[6] = '-';
        temp10 = -temp10;
    }
    else
    {
        output[6] = '+';
    }

    output[7] = '0' + ((temp10 / 1000) % 10);
    output[8] = '0' + ((temp10 / 100) % 10);
    output[9] = '0' + ((temp10 / 10) % 10);
    output[11] = '0' + (temp10 % 10);

    lcd_line(0, "RP2040 CHIP TEMP");
    lcd_line(1, output);
}