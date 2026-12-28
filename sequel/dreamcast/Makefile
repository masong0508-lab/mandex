# Source the KallistiOS environ.sh before building the disc.
GAME := gastronomical-horrors
OBJECTS := build/main.o build/market.o build/scene.o build/yard.o build/yard_furniture.o build/yard_people.o build/yard_pvr.o build/sound.o
CITY_FLAGS := -DY_PEOPLE_ACTIVE=192
CITY_SOURCES := yard.c yard_furniture.c yard_people.c
CITY_HEADERS := yard.h yard_numeric.h yard_furniture.h yard_people.h yard_fragments.h yard_construction.h ../core/structure_load.h
CAMPAIGN_HEADERS := campaign_save.h profile_save.h ../core/campaign_storage.h ../core/campaign.h ../core/profile.h ../core/profile_storage.h ../handheld/native_profile.h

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
build/main.o: main.c $(CAMPAIGN_HEADERS)
build/%.o: %.c | build
	kos-cc -std=gnu11 -O2 $(CITY_FLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

test: build/yard_furniture_recipe_ray_test build/yard_furniture_recipe_ray_ds_test build/yard_furniture_extent_test build/yard_furniture_extent_ds_test
test: build/yard_hub_resume_test build/yard_hub_resume_ds_test

test: build/yard_fragment_contact_work_test build/yard_fragment_contact_work_ds_test build/adapter_test build/profile_adapter_test build/yard_test build/yard_city_test build/yard_navigation_test build/yard_navigation_mask_test build/yard_navigation_mask_ds_test build/yard_support_test build/yard_trace_test build/yard_people_test build/yard_people_ds_test build/yard_people_walk_test build/yard_people_walk_ds_test build/yard_people_packing_test build/yard_people_packing_ds_test build/yard_numeric_test build/yard_numeric_ds_test build/yard_furniture_index_test build/structure_load_test build/yard_structure_test build/yard_construction_test build/yard_construction_gpu_test build/yard_debris_test build/yard_debris_ds_test build/yard_layer_pull_test build/yard_layer_pull_ds_test build/yard_budget_test build/yard_detach_pose_test build/yard_detach_pose_ds_test build/yard_release_work_test build/yard_release_work_ds_test build/yard_bounds_memo_test build/yard_rest_query_test build/yard_rest_query_ds_test build/yard_furniture_trace_work_test build/yard_furniture_trace_work_ds_test
	./build/yard_furniture_recipe_ray_test
	./build/yard_furniture_recipe_ray_ds_test
	./build/yard_furniture_extent_test
	./build/yard_furniture_extent_ds_test
	./build/yard_hub_resume_test
	./build/yard_hub_resume_ds_test
	./build/yard_fragment_contact_work_test
	./build/yard_fragment_contact_work_ds_test
	./build/adapter_test
	./build/profile_adapter_test
	./build/yard_test
	./build/yard_city_test
	./build/yard_navigation_test
	./build/yard_navigation_mask_test
	./build/yard_navigation_mask_ds_test
	./build/yard_support_test
	./build/yard_trace_test
	./build/yard_people_test
	./build/yard_people_ds_test
	./build/yard_people_walk_test
	./build/yard_people_walk_ds_test
	./build/yard_people_packing_test
	./build/yard_people_packing_ds_test
	./build/yard_numeric_test
	./build/yard_numeric_ds_test
	./build/yard_furniture_index_test
	./build/structure_load_test
	./build/yard_structure_test
	./build/yard_construction_test
	./build/yard_construction_gpu_test
	./build/yard_debris_test
	./build/yard_debris_ds_test
	./build/yard_layer_pull_test
	./build/yard_layer_pull_ds_test
	./build/yard_budget_test
	./build/yard_detach_pose_test
	./build/yard_detach_pose_ds_test
	./build/yard_release_work_test
	./build/yard_release_work_ds_test
	./build/yard_bounds_memo_test
	./build/yard_rest_query_test
	./build/yard_rest_query_ds_test
	./build/yard_furniture_trace_work_test
	./build/yard_furniture_trace_work_ds_test
	node ../test/structure_load_parity.js build/structure_load_test
	node ../test/yard_cascade.js

build/yard_hub_resume_test: yard_hub_resume_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) $< $(CITY_SOURCES) -lm -o $@

build/yard_hub_resume_ds_test: yard_hub_resume_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS $< $(CITY_SOURCES) -lm -o $@

build/yard_test: yard_test.c $(CITY_SOURCES) $(CITY_HEADERS) ../core/sling_pose.h ../core/sling_model.h ../core/sling_hands.h yard_pvr.c ../../test/stubs/kos.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -I../../test/stubs -DPVR_LIST_OP_POLY=0 -DPVR_FILTER_NONE=0 yard_test.c $(CITY_SOURCES) yard_pvr.c -lm -o $@

build/adapter_test: adapter_test.c main.c $(CITY_SOURCES) $(CITY_HEADERS) $(CAMPAIGN_HEADERS) ../core/sling_pose.h sound.h sound.c pixels.h menu.h ../core/input_latch.h ../core/market.h ../core/scene_text.h ../../dreamcast/dc_axis.h ../../test/stubs/kos.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -I../../test/stubs $< $(CITY_SOURCES) sound.c -lm -o $@

build/profile_adapter_test: profile_adapter_test.c main.c $(CITY_SOURCES) $(CITY_HEADERS) $(CAMPAIGN_HEADERS) $(wildcard ../core/*.h) ../core/market.c ../core/scene.c sound.h sound.c pixels.h menu.h ../../dreamcast/dc_axis.h ../../test/stubs/kos.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -I../../test/stubs $< $(CITY_SOURCES) sound.c ../core/market.c ../core/scene.c -lm -o $@

build/yard_people_test: yard_people_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_people_test.c $(CITY_SOURCES) -lm -o $@

build/yard_people_ds_test: yard_people_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_people_test.c $(CITY_SOURCES) -lm -o $@

build/yard_people_walk_test: yard_people_walk_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_people_walk_test.c yard.c yard_furniture.c -lm -o $@

build/yard_people_walk_ds_test: yard_people_walk_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_people_walk_test.c yard.c yard_furniture.c -lm -o $@

build/yard_people_packing_test: yard_people_packing_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_people_packing_test.c yard.c yard_furniture.c -lm -o $@

build/yard_people_packing_ds_test: yard_people_packing_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_people_packing_test.c yard.c yard_furniture.c -lm -o $@

build/yard_numeric_test: yard_numeric_test.c yard_numeric.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $< -lm -o $@

build/yard_numeric_ds_test: yard_numeric_test.c yard_numeric.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS $< -lm -o $@

build/yard_city_test: yard_city_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_city_test.c $(CITY_SOURCES) -lm -o $@

build/yard_navigation_test: yard_navigation_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_navigation_test.c $(CITY_SOURCES) -lm -o $@

build/yard_navigation_mask_test: yard_navigation_mask_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_navigation_mask_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_navigation_mask_ds_test: yard_navigation_mask_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_navigation_mask_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_support_test: yard_support_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_support_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_trace_test: yard_trace_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_trace_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_furniture_index_test: yard_furniture_index_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_furniture_index_test.c yard.c yard_people.c -lm -o $@

build/structure_load_test: ../test/structure_load_test.c ../core/structure_load.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $< -o $@

build/yard_structure_test: yard_structure_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_structure_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_construction_test: yard_construction_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections yard_construction_test.c yard.c -Wl,--gc-sections -lm -o $@

build/yard_construction_gpu_test: yard_construction_test.c $(CITY_HEADERS) ../handheld/yard_render.c | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -DY_CONSTRUCTION_GPU_TEST yard_construction_test.c -Wl,--gc-sections -lm -o $@

build/yard_debris_test: yard_debris_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_debris_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_debris_ds_test: yard_debris_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_debris_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_layer_pull_test: yard_layer_pull_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_layer_pull_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_layer_pull_ds_test: yard_layer_pull_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_layer_pull_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_budget_test: yard_budget_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_budget_test.c yard.c yard_people.c -lm -o $@

build/yard_detach_pose_test: yard_detach_pose_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_detach_pose_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_detach_pose_ds_test: yard_detach_pose_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_detach_pose_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_release_work_test: yard_release_work_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) yard_release_work_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_release_work_ds_test: yard_release_work_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS yard_release_work_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_bounds_memo_test: yard_bounds_memo_test.c yard_furniture.c $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS -finstrument-functions -ffunction-sections -fdata-sections $< -Wl,--gc-sections -lm -o $@

build/yard_rest_query_test: yard_rest_query_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -finstrument-functions yard_rest_query_test.c yard.c yard_people.c -lm -o $@

build/yard_rest_query_ds_test: yard_rest_query_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS -finstrument-functions yard_rest_query_test.c yard.c yard_people.c -lm -o $@

build/yard_furniture_trace_work_test: yard_furniture_trace_work_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -finstrument-functions -ffunction-sections -fdata-sections yard_furniture_trace_work_test.c yard.c yard_people.c -Wl,--gc-sections -lm -o $@

build/yard_furniture_trace_work_ds_test: yard_furniture_trace_work_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS -finstrument-functions -ffunction-sections -fdata-sections yard_furniture_trace_work_test.c yard.c yard_people.c -Wl,--gc-sections -lm -o $@

build/yard_fragment_contact_work_test: yard_fragment_contact_work_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -finstrument-functions yard_fragment_contact_work_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_fragment_contact_work_ds_test: yard_fragment_contact_work_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS -finstrument-functions yard_fragment_contact_work_test.c yard_furniture.c yard_people.c -lm -o $@

build/yard_furniture_extent_test: yard_furniture_extent_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -finstrument-functions $< yard.c yard_people.c -lm -o $@

build/yard_furniture_extent_ds_test: yard_furniture_extent_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS -finstrument-functions $< yard.c yard_people.c -lm -o $@

build/yard_furniture_recipe_ray_test: yard_furniture_recipe_ray_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror $(CITY_FLAGS) -finstrument-functions $< yard.c yard_people.c -lm -o $@

build/yard_furniture_recipe_ray_ds_test: yard_furniture_recipe_ray_test.c $(CITY_SOURCES) $(CITY_HEADERS) | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -DGH_HANDHELD_DS -finstrument-functions $< yard.c yard_people.c -lm -o $@

clean:
	rm -rf build $(GAME).elf $(GAME).cdi
