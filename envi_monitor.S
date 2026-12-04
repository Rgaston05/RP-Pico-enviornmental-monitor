
.syntax unified
.cpu cortex-m0plus
.thumb

.global envi_monitor_main

@ LCD functions
.extern lcd_init
.extern lcd_clear

@BME280 functions
.extern bme280_init
.extern bme280_read_temperature
.extern bme280_read_humidity
.extern bme280_read_pressure

@ BH1750 functions
.extern bh1750_init
.extern bh1750_read_light

@Application functions 
.extern display_environment_data
.extern delay_ms


.section .text
.thumb_func

envi_monitor_main:

    
@ Initialize LCD
    bl lcd_init
@ initalize BME280 
    bl bme280_init
@ initialize BH1750 
    bl bh1750_init

    


main_loop:

    
    @ Read  Temperature
    bl bme280_read_temperature
    mov r4, r0


    
    @ Read Humidity
    bl bme280_read_humidity
    mov r5, r0


    
    @ Read atm Pressure
    bl bme280_read_pressure
    mov r6, r0


    @Read ambient Light 
    bl bh1750_read_light
    mov r7, r0


    @ Prepare LCD function arg 
    mov r0, r4
    mov r1, r5 
    mov r2, r6
    mov r3, r7 
    

    
    @ Update LCD
    bl display_environment_data


    
    @ Wait 100 milliseconds 
    ldr r0, =1000
    bl delay_ms

    @ Repeat 
    b main_loop
