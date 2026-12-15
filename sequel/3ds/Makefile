# Standalone Homebrew Launcher program. SMDH title and icon are embedded.
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CTRULIB ?= $(DEVKITPRO)/libctru
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
TOOLS := $(DEVKITPRO)/tools/bin
BUILD := build
TARGET := gastronomical-horrors
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -std=gnu11 -O2 -Wall $(ARCH) -mword-relocations -ffunction-sections \
	-D__3DS__ -DY_PEOPLE_ACTIVE=192 -I$(CTRULIB)/include -MMD -MP
OBJECTS := $(addprefix $(BUILD)/,main.o market.o scene.o yard.o yard_furniture.o yard_people.o yard_render.o yard_hands.o)
CAMPAIGN_HEADERS := campaign_save.h profile_save.h ../core/campaign_storage.h ../core/campaign.h ../core/profile.h ../core/profile_storage.h ../handheld/native_profile.h ../handheld/profile_runtime.h

.PHONY: all clean
all: $(TARGET).3dsx

$(BUILD):
	mkdir -p $@

vpath %.c ../core ../dreamcast ../handheld
$(BUILD)/main.o: main.c $(CAMPAIGN_HEADERS)
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJECTS)
	$(CC) $(ARCH) -specs=3dsx.specs -Wl,--gc-sections $^ -L$(CTRULIB)/lib -lctru -lm -o $@

$(BUILD)/$(TARGET).smdh: icon.png | $(BUILD)
	$(TOOLS)/smdhtool --create "Gastronomical Horrors" "A Mandex Misadventure" "Mandex" $< $@

$(TARGET).3dsx: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).smdh
	$(TOOLS)/3dsxtool $< $@ --smdh=$(BUILD)/$(TARGET).smdh

clean:
	$(RM) -r $(BUILD) $(TARGET).3dsx

-include $(OBJECTS:.o=.d)
