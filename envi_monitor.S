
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
@RELEASE PERIPHERALS FROM RESET 
.equ RESET_CLR,             0x4000F000
.equ RESET_DONE,            0x4000c008 
.equ PERIPHERAL_RESET_MASK,   (1 << 5) | (1 << 8) | (1 << 3)

    ldr r0, =RESET_CLR
    ldr r1, =PERIPHERAL_RESET_MASK 
    str r1, [r0]                @clears ALL PERIPHERALS reset bit 
    ldr r0, =RESET_DONE

wait_PERIPHERALS_ready: 
    ldr r2, [r0]
    ands r2, r1
    cmp r2, r1
    bne wait_PERIPHERALS_ready 

@CONFIGURE GPIO4_CTRL & GPIO5_CTRL
.equ GPIO4_CTRL,              0x40014024
.equ GPIO5_CTRL,              0x4001402C
.equ GPIO_CTRL_MASK,          (1 << 4) | (1 << 3 ) | (1 << 2) | (1 << 1) | (1 << 0)
.equ GPIO_CTRL_I2C0,          0x03

// for GPIO4 
    ldr r0, =GPIO4_CTRL
    ldr r1, =GPIO_CTRL_MASK
    ldr r2, [r0]
    bics r2, r1
// assigning the I2C0 peripheral 
    ldr r1, =GPIO_CTRL_I2C0
    orrs r2, r1 
    str r2, [r0]

// for GPIO5 
    ldr r0, =GPIO5_CTRL 
    ldr r1, =GPIO_CTRL_MASK
    ldr r2, [r0]
    bics r2, r1
// assigining the I2C0 peripheral
    ldr r1, =GPIO_CTRL_I2C0
    orrs r2, r1
    str r2, [r0]

@CONFIGURE PADS_BANK0
.equ GPIO4_PADS,            0x4001c14
.equ GPIO5_PADS,            0x4001c18
.equ GPIO_PADS_MASK,        (1 << 7) | (1 << 6) | (1 << 5) | (1 << 4) |(1 << 3) | (1 << 2) | (1 << 1) 

.equ GPIO_PADS_CONFIG,       0x5A 

//for GPIO4 
    ldr r0, =GPIO4_PADS 
    ldr r1, =GPIO_PADS_MASK 
    ldr r2, [r0]
    bics r2, r1
//configuring bit field 
    ldr r1, =GPIO_PADS_CONFIG
    orrs r2, r1
    str r2, [r0]

//for GPIO5 
    ldr r0, =GPIO5_PADS 
    ldr r1, =GPIO_PADS_MASK 
    ldr r2, [r0]
    bics r2, r1 

    ldr r1, =GPIO_PADS_CONFIG 
    orrs r2, r1
    str r2, [r0]

@CONFIGURING I2CO PERIPHERAL 
.equ I2C0_PERIPHERAL,               0x40044000
.equ IC_ENABLE,                     0x40044000 + 0x6c 
.equ IC_ENABLE_STATUS,               0x40044000 + 0x9c
.equ IC_CON,                        0x40044000 + 0x00
.equ IC_SS_SCL_HCNT,                0x40044000 + 0x14 
.equ IC_SS_SCL_LCNT,                0x40044000 + 0x18 
.equ IC_TAR,                        0x40044000 + 0x04 
.equ IC_DATA_CMD,                   0x40044000 + 0x10 
.equ IC_STATUS,                     0x40044000 + 0x70 
.equ I2C0_MASK,                     (1 << 0)

//disabling the peripheral 
    ldr r0, =IC_ENABLE 
    ldr r1, =I2C0_MASK 
    ldr r2,[r0]
    bics r2, r1
    str r2,[r0]

    ldr r0, =IC_ENABLE_STATUS 

    wait_I2CO_ready: 
    ldr r2, [r0]
    ands r2, r1
    cmp  r2, #0
    bne wait_I2C0_ready 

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
