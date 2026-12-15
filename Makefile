# PillOS for RP2040 (Pico) - Makefile
#   make        build build/PillOS.uf2 (+ .bin flash image)
# No make? Use `python tools/build.py` (same result, finds your compiler).

TARGET    := PillOS
BUILD_DIR := build
FIRMWARE  := firmware
BOOT2DIR  := tools/boot2

CROSS_COMPILE ?= arm-none-eabi-
CC      := $(CROSS_COMPILE)gcc
LD      := $(CROSS_COMPILE)ld
OBJCOPY := $(CROSS_COMPILE)objcopy
SIZE    := $(CROSS_COMPILE)size

ARCH := -mcpu=cortex-m0plus -mthumb -mabi=aapcs
CFLAGS := $(ARCH) -std=c11 -O2 -g3 -Wall -Wextra \
          -ffunction-sections -fdata-sections -I$(FIRMWARE)

LDFLAGS := $(ARCH) -T$(FIRMWARE)/rp2040.ld -specs=nano.specs \
           -Wl,--gc-sections -Wl,--no-warn-rwx-segments \
           -Wl,-Map=$(BUILD_DIR)/$(TARGET).map \
           -Wl,--print-memory-usage -lc -lm

SRCS := $(wildcard $(FIRMWARE)/*.c)
OBJS := $(patsubst $(FIRMWARE)/%.c,$(BUILD_DIR)/%.o,$(SRCS))

ELF  := $(BUILD_DIR)/$(TARGET).elf
APP  := $(BUILD_DIR)/app.bin
B2O  := $(BUILD_DIR)/boot2.o
B2E  := $(BUILD_DIR)/boot2.elf
B2B  := $(BUILD_DIR)/boot2.bin
UF2  := $(BUILD_DIR)/$(TARGET).uf2
BIN  := $(BUILD_DIR)/$(TARGET).bin

all: $(UF2) $(BIN)
	@$(SIZE) $(ELF)

$(BUILD_DIR)/%.o: $(FIRMWARE)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS) $(FIRMWARE)/rp2040.ld
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(APP): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(B2O): $(BOOT2DIR)/boot2_w25q080.S | $(BUILD_DIR)
	$(CC) $(ARCH) -I$(BOOT2DIR) -c $< -o $@

$(B2E): $(B2O)
	$(LD) -Ttext=0 --build-id=none -e _stage2_boot $< -o $@

$(B2B): $(B2E)
	$(OBJCOPY) -O binary $< $@

$(UF2) $(BIN): $(B2B) $(APP) tools/make_uf2.py
	python tools/make_uf2.py $(B2B) $(APP) $(UF2) $(BIN)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# BOOTSEL flashing: hold BOOTSEL, plug USB, copy the .uf2, release.
flash: $(UF2)
	@echo "Hold BOOTSEL on the Pico, plug USB, then copy $(UF2) to the RPI-RP2 drive."

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean flash
