#include <stdint.h>
#include <stdbool.h>
#include "sensors.h"
#include "i2c.h"
#include "env_monitor.h"
/* BME280 calibration and floating-point compensation (Bosch formulas).
   All state explicitly initialized; no dependency on zeroed BSS. */
typedef struct {uint16_t t1,p1; int16_t t2,t3,p2,p3,p4,p5,p6,p7,p8,p9,h2,h4,h5; uint8_t h1,h3; int8_t h6;} Cal;
static Cal c; static uint8_t baddr,laddr; static bool bok,lok;
static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static int16_t s12(unsigned v){return (int16_t)((v&0x800)?(int)v-4096:(int)v);}
static bool bme_init(void){
    uint8_t id,a[26],h[7],s;
    for(baddr=0x76;baddr<=0x77;baddr++) if(i2c_read_reg(baddr,0xd0,&id,1)&&id==0x60)break;
    if(baddr>0x77)return false;
    if(!i2c_write_reg(baddr,0xe0,0xb6))return false;
    delay_ms(10);
    unsigned n;for(n=0;n<100;n++){if(!i2c_read_reg(baddr,0xf3,&s,1))return false;if(!(s&1))break;delay_ms(2);}if(n==100)return false;
    if(!i2c_read_reg(baddr,0x88,a,26)||!i2c_read_reg(baddr,0xe1,h,7))return false;
    c.t1=u16(a);c.t2=(int16_t)u16(a+2);c.t3=(int16_t)u16(a+4);c.p1=u16(a+6);
    c.p2=(int16_t)u16(a+8);c.p3=(int16_t)u16(a+10);c.p4=(int16_t)u16(a+12);c.p5=(int16_t)u16(a+14);c.p6=(int16_t)u16(a+16);c.p7=(int16_t)u16(a+18);c.p8=(int16_t)u16(a+20);c.p9=(int16_t)u16(a+22);
    c.h1=a[25];c.h2=(int16_t)u16(h);c.h3=h[2];c.h4=s12(((unsigned)h[3]<<4)|(h[4]&15));c.h5=s12(((unsigned)h[5]<<4)|(h[4]>>4));c.h6=(int8_t)h[6];
    return c.p1&&i2c_write_reg(baddr,0xf2,1)&&i2c_write_reg(baddr,0xf5,0xa0)&&i2c_write_reg(baddr,0xf4,0x27);
}
static bool bme_read(int *temp10,unsigned *hum10,unsigned *pa){
    uint8_t d[8];if(!i2c_read_reg(baddr,0xf7,d,8))return false;
    unsigned p=((unsigned)d[0]<<12)|((unsigned)d[1]<<4)|(d[2]>>4);
    unsigned t=((unsigned)d[3]<<12)|((unsigned)d[4]<<4)|(d[5]>>4);
    unsigned h=((unsigned)d[6]<<8)|d[7];if(p==0x80000||t==0x80000||h==0x8000)return false;
    double x=((double)t/16384.0-c.t1/1024.0)*c.t2;
    double y=(double)t/131072.0-c.t1/8192.0; double fine=x+y*y*c.t3;
    double tc=fine/5120.0;
    x=fine/2.0-64000.0;y=x*x*c.p6/32768.0;y+=x*c.p5*2.0;y=y/4.0+c.p4*65536.0;
    x=(c.p3*x*x/524288.0+c.p2*x)/524288.0;x=(1.0+x/32768.0)*c.p1;if(x==0)return false;
    double pressure=(1048576.0-p-y/4096.0)*6250.0/x;
    pressure+=(c.p9*pressure*pressure/2147483648.0+pressure*c.p8/32768.0+c.p7)/16.0;
    double humidity=fine-76800.0;
    humidity=(h-(c.h4*64.0+c.h5/16384.0*humidity))*(c.h2/65536.0*(1.0+c.h6/67108864.0*humidity*(1.0+c.h3/67108864.0*humidity)));
    humidity*=1.0-c.h1*humidity/524288.0;if(humidity<0)humidity=0;if(humidity>100)humidity=100;
    if(tc< -40||tc>85||pressure<30000||pressure>110000)return false;
    *temp10=(int)(tc*10.0+(tc<0?-0.5:0.5));*hum10=(unsigned)(humidity*10.0+0.5);*pa=(unsigned)(pressure+0.5);return true;
}
static bool bh_init(void){uint8_t cmd=0x10; laddr=0x23;if(i2c_transfer(laddr,&cmd,1,0,0))return true;laddr=0x5c;return i2c_transfer(laddr,&cmd,1,0,0);}
static bool bh_read(unsigned *lux){uint8_t d[2];if(!i2c_transfer(laddr,0,0,d,2))return false;*lux=(((unsigned)d[0]<<8)|d[1])*5u/6u;return true;}

static int32_t cached_h, cached_p;
void bme280_init(void){bok=bme_init(); cached_h=cached_p=SENSOR_ERROR; if(bok)delay_ms(20);}
void bh1750_init(void){lok=bh_init(); if(lok)delay_ms(200);}
/* Temperature read refreshes a coherent sample; humidity and pressure reuse it. */
int32_t bme280_read_temperature(void){
    int t; unsigned h,p;
    if(!bok)bme280_init();
    if(!bok || !bme_read(&t,&h,&p)){bok=false;cached_h=cached_p=SENSOR_ERROR;return SENSOR_ERROR;}
    cached_h=(int32_t)h; cached_p=(int32_t)p; return t;
}
int32_t bme280_read_humidity(void){return cached_h;}
int32_t bme280_read_pressure(void){return cached_p;}
int32_t bh1750_read_light(void){unsigned l; if(!lok)bh1750_init(); if(!lok||!bh_read(&l)){lok=false;return SENSOR_ERROR;}return (int32_t)l;}