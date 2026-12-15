CC ?= cc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Werror
SOURCES := test.c yard_hands.c ../dreamcast/yard.c ../dreamcast/yard_furniture.c ../dreamcast/yard_people.c ../core/market.c ../core/scene.c
ENGINE_HEADERS := $(wildcard ../core/*.h ../dreamcast/yard*.h)
.PHONY: test clean
test: build/handheld-test build/adapter-test build/hands-test build/hud-test build/gpu-math-test build/gpu-packet-test build/gpu-texture-test build/furniture-render-work-test build/furniture-render-work-cpu-test build/furniture-point-range-test
	mkdir -p build/images
	./build/handheld-test build/images
	./build/adapter-test
	./build/hands-test
	./build/hud-test
	./build/gpu-math-test
	./build/gpu-packet-test
	./build/gpu-texture-test
	./build/furniture-render-work-test
	./build/furniture-render-work-cpu-test
	./build/furniture-point-range-test
build/furniture-point-range-test: furniture_point_range_test.c yard_render.c yard_render.h ../ds/yard_gpu.h $(ENGINE_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -finstrument-functions -ffunction-sections -fdata-sections furniture_point_range_test.c -Wl,--gc-sections -lm -o $@
build/furniture-render-work-test: furniture_render_work_test.c ../dreamcast/yard_furniture_view_test.h yard_render.c yard_render.h ../ds/yard_gpu.h $(ENGINE_HEADERS) ../dreamcast/yard.c ../dreamcast/yard_furniture.c ../dreamcast/yard_people.c
	mkdir -p build
	$(CC) $(CFLAGS) -DGH_HANDHELD_DS -finstrument-functions -ffunction-sections -fdata-sections furniture_render_work_test.c ../dreamcast/yard.c ../dreamcast/yard_people.c -Wl,--gc-sections -lm -o $@
build/furniture-render-work-cpu-test: furniture_render_work_test.c ../dreamcast/yard_furniture_view_test.h yard_render.c yard_render.h $(ENGINE_HEADERS) ../dreamcast/yard.c ../dreamcast/yard_furniture.c ../dreamcast/yard_people.c
	mkdir -p build
	$(CC) $(CFLAGS) -DFURNITURE_RENDER_CPU -finstrument-functions -ffunction-sections -fdata-sections furniture_render_work_test.c ../dreamcast/yard.c ../dreamcast/yard_people.c -Wl,--gc-sections -lm -o $@
build/gpu-texture-test: gpu_texture_test.c yard_render.c yard_render.h ../ds/yard_gpu.c ../ds/yard_gpu.h $(ENGINE_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DGH_HANDHELD_DS -DARM9 -I../../ds/bare -ffunction-sections -fdata-sections gpu_texture_test.c yard_render.c -Wl,--gc-sections -lm -o $@
build/gpu-packet-test: gpu_packet_test.c yard_render.c yard_render.h ../ds/yard_gpu.h $(ENGINE_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -ffunction-sections -fdata-sections gpu_packet_test.c -Wl,--gc-sections -lm -o $@
build/gpu-math-test: gpu_math_test.c yard_render.c yard_render.h ../ds/yard_gpu.h $(ENGINE_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -ffunction-sections -fdata-sections gpu_math_test.c -Wl,--gc-sections -lm -o $@
build/handheld-test: $(SOURCES) yard_render.c yard_render.h yard_hands.h yard_ui.h yard_controls.h runtime.h $(ENGINE_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SOURCES) -lm -o $@
build/adapter-test: adapter_test.c ../3ds/main.c ../3ds/display.h ../3ds/clock.h ../3ds/campaign_save.h $(SOURCES) yard_render.c yard_render.h yard_hands.h yard_ui.h yard_controls.h runtime.h yard_audio.h sound.h ../../test/stubs/3ds.h $(ENGINE_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DY_PEOPLE_ACTIVE=192 -I../../test/stubs adapter_test.c yard_render.c $(filter-out test.c,$(SOURCES)) -lm -o $@
build/hands-test: hands_test.c yard_hands.c yard_hands.h yard_ui.h ../core/sling_hands.h ../core/sling_model.h ../core/sling_pose.h ../dreamcast/yard.h
	mkdir -p build
	$(CC) $(CFLAGS) hands_test.c -lm -o $@
build/hud-test: hud_test.c yard_render.c yard_render.h yard_hands.c yard_hands.h yard_ui.h ../ds/yard_gpu.h $(ENGINE_HEADERS) $(filter-out test.c ../core/market.c,$(SOURCES))
	mkdir -p build
	$(CC) $(CFLAGS) -DGH_HANDHELD_DS -ffunction-sections -fdata-sections hud_test.c $(filter-out test.c ../core/market.c,$(SOURCES)) -Wl,--gc-sections -lm -o $@
clean:
	rm -rf build
