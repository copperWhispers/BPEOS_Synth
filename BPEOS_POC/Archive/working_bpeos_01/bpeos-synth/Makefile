# BPEOS synth - NUCLEO-F446RE, FreeRTOS V11.3.1. Build on Arch with arm-none-eabi-gcc + Make.
TARGET  = bpeos-synth
BUILD   = build
BSP     = bsp/nucleo_f446re
RTOS    = rtos/FreeRTOS-Kernel

SRCS = startup/startup_stm32f446.c startup/syscalls.c \
       $(BSP)/system_stm32f446.c $(BSP)/bsp_clock.c \
       drivers/console_uart.c drivers/midi_uart.c drivers/i2s_audio.c \
       drivers/display.c drivers/controls.c drivers/qspi_flash.c \
       app/main.c app/midi.c app/synth.c \
       tst/fault.c tst/rt_stats.c \
       $(RTOS)/tasks.c $(RTOS)/queue.c $(RTOS)/list.c $(RTOS)/timers.c $(RTOS)/event_groups.c \
       $(RTOS)/stream_buffer.c $(RTOS)/portable/GCC/ARM_CM4F/port.c $(RTOS)/portable/MemMang/heap_4.c

INC  = -Iconfig -I$(BSP) -Idrivers -Iapp -Itst -I$(RTOS)/include -I$(RTOS)/portable/GCC/ARM_CM4F

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
GDB     = arm-none-eabi-gdb
ARCH    = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS  = $(ARCH) -O2 -g3 -std=c11 -Wall -Wextra -Werror -ffunction-sections -fdata-sections $(INC)
LDFLAGS = $(ARCH) -Tlinker/stm32f446re.ld --specs=nano.specs -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map
LDLIBS  = -lm -lc -lgcc

OBJS = $(addprefix $(BUILD)/,$(SRCS:.c=.o))
OCD  = openocd -f board/st_nucleo_f4.cfg
TTY ?= /dev/ttyACM0

all: $(BUILD)/$(TARGET).elf

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) linker/stm32f446re.ld
	$(CC) $(LDFLAGS) $(OBJS) $(LDLIBS) -o $@
	$(OBJCOPY) -O binary $@ $(BUILD)/$(TARGET).bin
	$(SIZE) $@

flash: $(BUILD)/$(TARGET).elf
	$(OCD) -c "program $< verify reset exit"

# Terminal 1: make ocd     Terminal 2: make gdb
ocd:
	$(OCD)
gdb: $(BUILD)/$(TARGET).elf
	$(GDB) $< -ex "target extended-remote :3333" -ex "monitor reset halt" -ex "load"

term:
	picocom -b 115200 --imap lfcrlf $(TTY)

test:
	@mkdir -p $(BUILD)/host
	gcc -std=c11 -Wall -Wextra -Werror -O2 -Iapp -Iconfig tests/host/test_midi.c app/midi.c -o $(BUILD)/host/test_midi
	./$(BUILD)/host/test_midi
	gcc -std=c11 -Wall -Wextra -Werror -O2 -Iapp -Iconfig tests/host/test_synth.c app/synth.c -lm -o $(BUILD)/host/test_synth
	./$(BUILD)/host/test_synth

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
.PHONY: all flash ocd gdb term test clean
