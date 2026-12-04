	.syntax unified
	.cpu cortex-m0plus
	.thumb

	.global main

	.extern clock_init_125mhz
	.extern reset_iobank0_pads
	.extern envi_monitor_main
	
	.section .text.main, "ax", %progbits
	.thumb_func
main:
@intialize system clock 
	bl clock_init_125mhz
@Reset GPIO bank pads
	bl reset_iobank0_pads
@Start enviornmental monitoring application
	bl envi_monitor_main
	
1:
	b 1b
