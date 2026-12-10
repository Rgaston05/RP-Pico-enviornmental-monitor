TARGET = firmware
CPU = cortex-m0plus
MODE ?= monitor

CC = arm-none-eabi-gcc
AS = arm-none-eabi-as
NM = arm-none-eabi-nm

.DEFAULT_GOAL := all

COMMON = boot2.o startup.o init.o lcd.o env_monitor.o

ifeq ($(MODE),monitor)
OBJS = $(COMMON) main.o monitor_entry.o sensors.o i2c.o
else
OBJS = $(COMMON) main.o
endif

.PHONY: all uf2 bin clean

all: $(TARGET).elf

%.o: %.s
	$(AS) -mcpu=$(CPU) -mthumb -o $@ $<

%.o: %.S
	$(CC) -mcpu=$(CPU) -mthumb -c -o $@ $<

%.o: %.c
	$(CC) -mcpu=$(CPU) -mthumb -ffreestanding -fno-builtin -Os -c -o $@ $<

monitor_entry.o: envi_monitor.S
	$(CC) -x assembler-with-cpp -mcpu=$(CPU) -mthumb -c $< -o $@
	$(NM) $@ | grep 'T envi_monitor_main'

init.o: init.inc

$(TARGET).elf: $(OBJS) linker.ld
	$(CC) -nostdlib -nostartfiles -T linker.ld \
	-mcpu=$(CPU) -mthumb \
	-Wl,-Map=$(TARGET).map \
	-o $@ $(OBJS) -lgcc

bin: $(TARGET).elf
	arm-none-eabi-objcopy -O binary $(TARGET).elf $(TARGET).bin

uf2: bin
	python3 bin2uf2.py $(TARGET).bin $(TARGET).uf2

clean:
	rm -f *.o *.elf *.bin *.uf2 *.map *.lst