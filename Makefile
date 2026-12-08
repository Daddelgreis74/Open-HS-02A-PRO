CC      := arm-none-eabi-gcc
OBJCOPY := arm-none-eabi-objcopy
SIZE    := arm-none-eabi-size

CFLAGS  := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
           -Os -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections -Iinclude
LDFLAGS := -nostdlib -Wl,--gc-sections -Tlinker/n32g43x_app.ld

SRCS := src/startup.c src/st7735s.c src/imu.c src/adc.c src/hardware.c src/flash_cfg.c src/ui.c src/main.c
OBJS := $(patsubst src/%.c,build/%.o,$(SRCS))

all: build/APP_HS_02A_CUSTOM.bin screenshots

screenshots:
	node tools/render_screenshots.js

build/%.o: src/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/hs02a_custom.elf: $(OBJS) linker/n32g43x_app.ld
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $@
	$(SIZE) $@

build/hs02a_custom.bin: build/hs02a_custom.elf
	$(OBJCOPY) -O binary $< $@

build/APP_HS_02A_CUSTOM.bin: build/hs02a_custom.bin tools/pack_firmware.js
	node tools/pack_firmware.js $< $@

clean:
	rm -rf build
