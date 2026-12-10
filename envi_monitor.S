.syntax unified
.cpu cortex-m0plus
.thumb

.global envi_monitor_main

.extern lcd_init
.extern lcd_line
.extern display_chip_temperature
.extern delay_ms

.section .text
.thumb_func

@ Hardware register definitions

.equ RESET_CLR,     0x4000F000
.equ RESET_DONE,    0x4000C008

.equ CLK_ADC_CTRL,  0x40008060
.equ CLK_ADC_DIV,   0x40008064

.equ ADC_CS,        0x4004C000
.equ ADC_RESULT,    0x4004C004

.equ RESET_MASK, 0x120
.equ ADC_CONFIG,    0x4003
.equ ADC_START,     0x4007
.equ ADC_READY,     0x100

envi_monitor_main:

@ ========================================
@ RELEASE REQUIRED PERIPHERALS FROM RESET
@ ========================================

    ldr r0, =RESET_CLR
    ldr r1, =RESET_MASK
    str r1, [r0]

    ldr r0, =RESET_DONE

wait_reset:
    ldr r2, [r0]
    ands r2, r1
    cmp r2, r1
    bne wait_reset

@ ========================================
@ INITIALIZE LCD
@ ========================================

    bl lcd_init

    movs r0, #0
    ldr r1, =boot_message
    bl lcd_line

    movs r0, #1
    ldr r1, =adc_message
    bl lcd_line

@ ========================================
@ CONFIGURE ADC CLOCK
@ ========================================

   @ CONFIGURE ADC CLOCK

    @ Disable ADC clock
    ldr r0, =CLK_ADC_CTRL
    movs r1, #0
    str r1, [r0]

    @ Set clock divider to 1
    ldr r0, =CLK_ADC_DIV
    ldr r1, =0x100
    str r1, [r0]

    @ Select XOSC as clock source
    ldr r0, =CLK_ADC_CTRL
    movs r1, #0x60
    str r1, [r0]

    @ Enable ADC clock
    ldr r1, =0x860
    str r1, [r0]

    @ Release ADC from reset
    ldr r0, =RESET_CLR
    movs r1, #1
    str r1, [r0]

    @ Verify ADC reset completion
    ldr r0, =RESET_DONE
    ldr r3, =2000000

wait_adc_reset:
    ldr r2, [r0]
    tst r2, r1
    bne adc_reset_complete

    subs r3, #1
    bne wait_adc_reset

    b adc_error

adc_reset_complete:

@ ========================================
@ CONFIGURE ADC PERIPHERAL
@ ========================================

    @ Enable ADC
    @ Enable internal temperature sensor
    @ Select ADC channel 4

    ldr r0, =ADC_CS
    ldr r1, =ADC_CONFIG
    str r1, [r0]

    movs r0, #10
    bl delay_ms

@ ========================================
@ MAIN MEASUREMENT LOOP
@ ========================================

main_loop:

    @ Wait until ADC is ready

    ldr r0, =ADC_CS
    ldr r1, =ADC_READY
    ldr r3, =2000000

wait_adc:

    ldr r2, [r0]
    tst r2, r1
    bne start_conversion

    subs r3, #1
    bne wait_adc

    b adc_error

start_conversion:

    @ Initiate single ADC conversion

    ldr r1, =ADC_START
    str r1, [r0]

    ldr r1, =ADC_READY
    ldr r3, =2000000

wait_conversion:

    ldr r2, [r0]
    tst r2, r1
    bne conversion_complete

    subs r3, #1
    bne wait_conversion

    b adc_error

conversion_complete:

    @ Read ADC measurement
    ldr r0, =ADC_RESULT
    ldr r0, [r0]

    @ Pass raw ADC value to C function
    bl display_chip_temperature

    @ Update once per second
    ldr r0, =1000
    bl delay_ms

    b main_loop

@ ========================================
@ ADC ERROR HANDLING
@ ========================================

adc_error:

    movs r0, #1
    ldr r1, =error_message
    bl lcd_line

error_stop:
    b error_stop

@ ========================================
@ LCD MESSAGES
@ ========================================

.align 2

boot_message:
    .asciz "RP2040 MONITOR"

adc_message:
    .asciz "Starting ADC"

error_message:
    .asciz "ADC TIMEOUT"

.align 2
.ltorg