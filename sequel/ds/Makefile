# Hardware DS image, using the original game's tested ARM7 and ARM9 startup.
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
OBJCOPY := $(DEVKITARM)/bin/arm-none-eabi-objcopy
NDSTOOL := $(DEVKITPRO)/tools/bin/ndstool
TARGET := gastronomical-horrors
BARE := ../../ds/bare
CORE := ../core
BUILD := build

ARM9 := -mcpu=arm946e-s -marm -DARM9 -DGH_DS_VRAM -DGH_HANDHELD_DS
ARM7 := -mcpu=arm7tdmi -marm
CFLAGS := -std=gnu11 -O2 -Wall -ffunction-sections -fdata-sections -I$(BARE) -MMD -MP
GAME := $(addprefix $(BUILD)/,crt0_9.o main.o market.o scene.o hw9.o heap.o cache.o yard.o yard_furniture.o yard_people.o yard_render.o yard_hands.o yard_gpu.o)
CAMPAIGN_HEADERS := campaign_save.h profile_save.h ../core/campaign_storage.h ../core/campaign.h ../core/profile.h ../core/profile_storage.h ../handheld/native_profile.h ../handheld/profile_runtime.h

.PHONY: all clean
all: $(TARGET).nds

$(BUILD):
	mkdir -p $@

vpath %.c $(CORE) $(BARE) ../dreamcast ../handheld
$(BUILD)/main.o: main.c $(CAMPAIGN_HEADERS)
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) $(ARM9) -c $< -o $@

$(BUILD)/crt0_9.o: $(BARE)/crt0_9.S | $(BUILD)
	$(CC) $(ARM9) -c $< -o $@

$(BUILD)/arm9.elf: $(GAME) arm9.ld
	$(CC) $(ARM9) -nostartfiles -specs=nosys.specs -T arm9.ld \
		-Wl,--gc-sections,--wrap=dmaCopy,--wrap=soundPlayWave $(GAME) -o $@ -lm -lc -lgcc

# Match the original game's pre-VBlank poll. A background DMA started
# just after the swap can otherwise span the ARM7's input scanline.
$(BUILD)/arm7.o: $(BARE)/arm7.c $(BARE)/key_snapshot.h Makefile | $(BUILD)
	$(CC) $(ARM7) -Os -ffreestanding -DMX_COHERENT_KEYS -DMX_ARM7_POLL_LINE=190 -c $< -o $@

$(BUILD)/crt0_7.o: $(BARE)/crt0_7.S | $(BUILD)
	$(CC) $(ARM7) -c $< -o $@

$(BUILD)/arm7.elf: $(BUILD)/crt0_7.o $(BUILD)/arm7.o $(BARE)/arm7.ld
	$(CC) $(ARM7) -nostartfiles -nostdlib -T $(BARE)/arm7.ld $(filter %.o,$^) -o $@ -lgcc

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary $< $@

$(TARGET).nds: $(BUILD)/arm9.bin $(BUILD)/arm7.bin icon.bmp ../../tools/ntr_patch.py
	$(NDSTOOL) -c $(BUILD)/raw.nds -h 0x4000 -9 $(BUILD)/arm9.bin -7 $(BUILD)/arm7.bin \
		-r9 0x02000000 -e9 0x02000800 -r7 0x02380000 -e7 0x02380000 \
		-g GHME 00 GASTROHORROR -b icon.bmp 'Gastronomical Horrors;A Mandex Misadventure;Midnight Food Market'
	python3 ../../tools/ntr_patch.py $(BUILD)/raw.nds $@

clean:
	$(RM) -r $(BUILD) $(TARGET).nds

-include $(GAME:.o=.d)
