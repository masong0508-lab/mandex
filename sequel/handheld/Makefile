CC ?= cc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror
SOURCES := test.c ../dreamcast/yard.c ../dreamcast/yard_furniture.c ../dreamcast/yard_people.c ../core/market.c ../core/scene.c
.PHONY: test clean
test: build/handheld-test build/adapter-test
	mkdir -p build/images
	./build/handheld-test build/images
	./build/adapter-test
build/handheld-test: $(SOURCES) yard_render.c yard_render.h yard_ui.h yard_controls.h runtime.h ../dreamcast/yard.h ../dreamcast/yard_people.h
	mkdir -p build
	$(CC) $(CFLAGS) $(SOURCES) -lm -o $@
build/adapter-test: adapter_test.c ../3ds/main.c ../3ds/display.h ../3ds/clock.h $(SOURCES) yard_render.c yard_render.h yard_ui.h yard_controls.h runtime.h yard_audio.h sound.h ../../test/stubs/3ds.h
	mkdir -p build
	$(CC) $(CFLAGS) -DY_PEOPLE_ACTIVE=192 -I../../test/stubs adapter_test.c yard_render.c $(filter-out test.c,$(SOURCES)) -lm -o $@
clean:
	rm -rf build
