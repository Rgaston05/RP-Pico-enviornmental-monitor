
.syntax unified
.cpu cortex-m0plus
.thumb

.global envi_monitor_main

.extern lcd_init
.extern lcd_clear

.extern bme280_init
.extern bme280_read_temperature
.extern bme280_read_humidity
.extern bme280_read_pressure

.extern bh1750_init
.extern bh1750_read_light

.extern pms5003_init
.extern pms5003_read_pm25

.extern display_environment_data
.extern delay_ms


.section .text

envi_monitor_main:

    
    @ Initialize peripherals
    bl lcd_init

    bl bme280_init

    bl bh1750_init

    bl pms5003_init


main_loop:

    
    @ Temperature
    bl bme280_read_temperature
    mov r4, r0


    
    @ Humidity
    bl bme280_read_humidity
    mov r5, r0


    
    @ Pressure
    bl bme280_read_pressure
    mov r6, r0


    
    @ Light level
    bl bh1750_read_light
    mov r7, r0


    
    @ PM2.5
    bl pms5003_read_pm25



    @ r0 currently contains PM2.5
    
    @ Update LCD
    bl display_environment_data


    
    @ Delay
    ldr r0, =1000
    bl delay_ms


    b main_loop
