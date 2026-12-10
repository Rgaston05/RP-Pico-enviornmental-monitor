.syntax unified
	.cpu cortex-m0plus
	.thumb

	.global main

	.extern clock_init_125mhz
	.extern init_iobank0_pads
	.extern envi_monitor_main
	
	.section .text.main, "ax", %progbits
	.thumb_func
main:
@ Release GPIO banks first, matching the working diagnostic
	bl init_iobank0_pads
@ Initialize the system clock
	bl clock_init_125mhz
@Start enviornmental monitoring application
	bl envi_monitor_main
	
1:
	b 1b