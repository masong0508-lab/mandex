CLANG ?= clang
PYTHON ?= python3

CORE := ../core
ENGINE := build/market.wasm
HTML := build/gastronomical-horrors.html
EXPORTS := gh_init gh_step gh_draw gh_pixels gh_state gh_caption gh_area gh_prompt gh_board_selection gh_location_name gh_route_percent
EXPORTS += gh_wreck_number gh_wreck_progress gh_wreck_restore gh_wreck_controls
EXPORTS += gh_sling_step gh_sling_reset gh_sling_draw gh_sling_vertices gh_sling_pose gh_hands_draw
EXPORTS += gh_town_progress gh_town_restore gh_town_total gh_town_mode gh_story_yard_dispatch
EXPORTS += gh_campaign_cursor gh_campaign_cleared gh_campaign_missions gh_campaign_level gh_campaign_job
EXPORTS += gh_campaign_active gh_campaign_complete gh_campaign_title gh_campaign_brief
EXPORTS += gh_campaign_resume gh_campaign_suspend gh_campaign_begin_job gh_campaign_complete_job
EXPORTS += gh_campaign_encode gh_campaign_restore gh_campaign_save_buffer gh_campaign_save_status gh_campaign_set_save_status
EXPORTS += gh_profile_encode gh_profile_restore gh_profile_valid gh_profile_key gh_profile_keep_on_restart
EXPORTS += gh_profile_restore_browser
EXPORTS += gh_profile_save_buffer gh_profile_save_size gh_profile_key_size
EXPORTS += gh_hub_districts
OPTIMIZE ?= -O2
# Prioritize execution speed in the mobile browser over minimum binary size.
CFLAGS := --target=wasm32 -mbulk-memory -std=c11 $(OPTIMIZE) -Wall -Wextra -ffreestanding -nostdlib -I$(CORE)
LDFLAGS := -Wl,--no-entry -Wl,--export-memory -Wl,--strip-all $(foreach name,$(EXPORTS),-Wl,--export=$(name))

all: $(HTML)

$(ENGINE): $(CORE)/market.c $(CORE)/scene.c caption.c mandex.c Makefile $(wildcard $(CORE)/*.h) ../../art/manspr.h
	mkdir -p $(@D)
	$(CLANG) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

SALVAGE := salvage.js market_art.js market_gl.js midnight.js salvage.css salvage.html
$(HTML): game.html play.js $(SALVAGE) $(ENGINE) pack.py
	$(PYTHON) pack.py game.html play.js $(ENGINE) $@

.PHONY: all
