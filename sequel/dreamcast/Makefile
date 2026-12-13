# Source the KallistiOS environ.sh before building the disc.
GAME := gastronomical-horrors
OBJECTS := build/main.o build/market.o build/scene.o build/yard.o build/yard_pvr.o build/sound.o

.PHONY: all test clean
.DELETE_ON_ERROR:
all: $(GAME).cdi

$(GAME).cdi: $(GAME).elf
	mkdcdisc --allow-overwrite -N -e $< -o $@ -n GHMARKET

$(GAME).elf: $(OBJECTS)
	kos-cc -o $@ $^ -lm

build:
	mkdir -p $@

vpath %.c ../core
build/%.o: %.c | build
	kos-cc -std=gnu11 -O2 -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

test: build/adapter_test build/yard_test
	./build/adapter_test
	./build/yard_test

build/yard_test: yard_test.c yard.c yard.h ../core/sling_pose.h ../core/sling_model.h ../core/sling_hands.h yard_pvr.c ../../test/stubs/kos.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I../../test/stubs -DPVR_LIST_OP_POLY=0 -DPVR_FILTER_NONE=0 yard_test.c yard.c yard_pvr.c -lm -o $@

build/adapter_test: adapter_test.c main.c yard.c yard.h ../core/sling_pose.h sound.h sound.c pixels.h menu.h ../core/input_latch.h ../core/market.h ../core/scene_text.h ../../dreamcast/dc_axis.h ../../test/stubs/kos.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I../../test/stubs $< yard.c sound.c -lm -o $@

clean:
	rm -rf build $(GAME).elf $(GAME).cdi
