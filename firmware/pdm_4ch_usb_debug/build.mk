# Optional command-line build. STM32CubeIDE is the main way to build.
# Uses the Arm GNU Toolchain (arm-none-eabi-gcc, objcopy, size) on PATH.
TARGET := pdm_4ch_usb_debug
BUILD := build
PREFIX ?= arm-none-eabi-
CC := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE := $(PREFIX)size
CPU := -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
INC := Core/Inc Drivers/STM32H7xx_HAL_Driver/Inc \
       Drivers/STM32H7xx_HAL_Driver/Inc/Legacy Drivers/BSP/STM32H7xx_Nucleo \
       Drivers/CMSIS/Device/ST/STM32H7xx/Include Drivers/CMSIS/Include \
       USB_DEVICE/App USB_DEVICE/Target Middlewares/ST/STM32_USB_Device_Library/Core/Inc
CPPFLAGS := $(addprefix -I,$(INC)) -DSTM32H753xx -DUSE_HAL_DRIVER -DUSE_PWR_LDO_SUPPLY
CFLAGS := $(CPU) -std=gnu11 -Og -g3 -Wall -Wextra -ffunction-sections -fdata-sections -MMD -MP
LDFLAGS := $(CPU) -TSTM32H753ZITX_FLASH.ld --specs=nano.specs --specs=nosys.specs \
           -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map
SOURCES := $(wildcard Core/Src/*.c) $(wildcard Drivers/STM32H7xx_HAL_Driver/Src/*.c) \
           $(wildcard Drivers/BSP/STM32H7xx_Nucleo/*.c) \
           $(wildcard Middlewares/ST/STM32_USB_Device_Library/Core/Src/*.c) \
           $(wildcard USB_DEVICE/App/*.c) $(wildcard USB_DEVICE/Target/*.c)
OBJECTS := $(addprefix $(BUILD)/,$(SOURCES:.c=.o)) $(BUILD)/Core/Startup/startup_stm32h753zitx.o
.PHONY: all clean host-test
all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex
$(BUILD)/$(TARGET).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -Wl,--start-group -lc -lm -Wl,--end-group -o $@
	$(SIZE) $@
$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(CPU) -g3 -x assembler-with-cpp -c $< -o $@
$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary $< $@
$(BUILD)/%.hex: $(BUILD)/%.elf
	$(OBJCOPY) -O ihex $< $@
host-test:
	@mkdir -p $(BUILD)
	gcc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -DPDM_HOST_TEST \
	-Itests/fakes -ICore/Inc -IUSB_DEVICE/App -IMiddlewares/ST/STM32_USB_Device_Library/Core/Inc \
	tests/test_audio.c Core/Src/audio_capture.c USB_DEVICE/App/usbd_pdm_audio.c -o $(BUILD)/test_audio
	$(BUILD)/test_audio
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Wno-pointer-to-int-cast -fsanitize=undefined -DPDM_HOST_TEST \
	-Itests/fakes -ICore/Inc -IUSB_DEVICE/App -IMiddlewares/ST/STM32_USB_Device_Library/Core/Inc \
	tests/test_enumeration.c Core/Src/audio_capture.c USB_DEVICE/App/usbd_pdm_audio.c \
	USB_DEVICE/App/usbd_desc.c Middlewares/ST/STM32_USB_Device_Library/Core/Src/*.c -o $(BUILD)/test_enumeration
	$(BUILD)/test_enumeration
clean:
	rm -rf $(BUILD)
-include $(OBJECTS:.o=.d)
