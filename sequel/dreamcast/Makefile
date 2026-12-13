# Source the KallistiOS environ.sh before building the disc.
GAME := gastronomical-horrors
OBJECTS := build/main.o build/market.o build/scene.o

.PHONY: all test clean
.DELETE_ON_ERROR:
all: $(GAME).cdi

$(GAME).cdi: $(GAME).elf
	mkdcdisc --allow-overwrite -N -e $< -o $@ -n GHMARKET

$(GAME).elf: $(OBJECTS)
	kos-cc -o $@ $^

build:
	mkdir -p $@

vpath %.c ../core
build/%.o: %.c | build
	kos-cc -std=gnu11 -O2 -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

test: build/adapter_test
	./build/adapter_test

build/adapter_test: adapter_test.c main.c pixels.h menu.h ../core/input_latch.h ../core/market.h ../core/scene_text.h ../../dreamcast/dc_axis.h ../../test/stubs/kos.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I../../test/stubs $< -o $@

clean:
	rm -rf build $(GAME).elf $(GAME).cdi
