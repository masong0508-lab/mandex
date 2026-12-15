# Sequel Campaign Implementation Plan

> **For agentic workers:** Use superpowers:subagent-driven-development or superpowers:executing-plans. Steps use checkbox syntax.

**Goal:** A complete saved route alternating six 3D missions and four250-property blocks, a final property and ending.

**Architecture:** Shared C schedule and validated progress own every transition. Browser and native adapters launch the existing yards with an explicit campaign ticket. Independent platform persistence encodes the same16-byte checkpoint.

**Tech Stack:** C99, WebAssembly, JavaScript, existing DS/3DS/Dreamcast adapters.

**Spec:** docs/superpowers/specs/2026-12-14-sequel-campaign-250.md

## Global Constraints

- Preserve existing content IDs, observed state offsets, legacy story/contact/town/arcade progress and physics budgets.
- Keep1001 property IDs,6 production 3D jobs and1007 ordered encounters.
- Required mission cursors are0,251,502,753,1004,1006; ending is1007.
- Property credit occurs after its final section only; no credit from freeplay.
- Browser, DS/DSi,3DS and Dreamcast use the same progression functions.
- Unavailable rendering or storage cannot fabricate a clear or silently erase progress.

## Review Focus

- Held Use/touch crossing into/out of a yard: no skipped gate or instant launch.
- Winning then rebuilding/leaving/reloading: completion is already saved once.
- Freeplay, original story and out-of-order town permits: campaign credit unchanged.
- Torn/old/truncated save slots: retain the most recent valid checkpoint.
- Property251 lies inside a street: schedule follows property ID, not district total.

## Task1: Shared route and actual property completion

**Files:** core/campaign.h,campaign_run.h,market.h,market.c,scene.c,wreck_run.h; test/campaign_test.c (all undersequel/).

**Interfaces:** The API is declared in sequel/core/campaign.h. `gh_campaign_resume` opens the next encounter. `gh_campaign_job` supplies the pending job. `gh_campaign_begin_job` grants a session ticket; `gh_campaign_complete_job` validates and consumes it. `gh_campaign_suspend` leaves without credit. Encoded checkpoints are16bytes.

- [x] Write/run failing schedule, handshake, real property-section and save validation tests.
- [x] Implement appended controller, physical gate progression, briefings/ending and retry behavior.
- [x] Run campaign, market, wreck and town regressions with unchanged legacy expectations.

## Task2: Browser play and immediate checkpointing

**Files:** sequel/web/{game.html,play.js,midnight.js,caption.c,Makefile,salvage.html,salvage.css}; a minimal hub sign in salvage.js; sequel/test/campaign_browser.py and existing navigation fixtures affected by the removed shortcut.

**Interfaces:** Consume the shared campaign API; add a distinct campaign launch/callback mode to midnightSalvage. Export checkpoint memory through caption.c.

- [x] Remove the redundant top 3D button. Enter a walkable hub from the market sign or pause menu; select campaign, original story and practice through its physical dispatcher.
- [x] Add nearby contextual resident interaction, next objective/range, Continue/Leave and unavailable-renderer behavior. Hub destruction never credits a mission.
- [x] Credit/save the first real world.finished edge before Continue; preserve all freeplay/old-story callbacks.
- [ ] Add meaningful browser boundary fixtures via production checkpoint restore; opening real gameplay, reload, final ending, touch and storage-failure routes.

## Task3: Native storage

**Files:** sequel/core/campaign_storage.h; sequel/{ds,3ds,dreamcast}/campaign_save.h; focused host storage tests and necessary platformMakefiles only.

**Interfaces:** Each platform header exposes `gh_campaign_storage_init(void)`, `gh_campaign_storage_poll(void)`, explicit `gh_campaign_storage_retry(void)` and consumable `gh_campaign_storage_did_io(void)`. They consume16-byte core encode/restore, report status through `gh_campaign_set_save_status`, and never modify gameplay progress directly. Parent/native adapter implementer owns main.c calls and resets timing accumulators after real blocking I/O. Retry happens at the hub with the core encounter suspended, and re-reads unknown existing records before any replacement.

- [x] Test A/B checksum/generation selection, torn writes and failure paths before implementation.
- [x] Use independent save names and compact alternating slots; DS requires bounded offset-aware cartridge writes, not whole-save replacement.
- [ ] Verify host round-trip and actual SDK compilation; report hardware-only gaps.

## Task4: Native campaign flow

**Files:** sequel/handheld/{runtime.h,yard_ui.h,test.c,adapter_test.c,yard_render.c}; sequel/{ds,3ds,dreamcast}/main.c; sequel/dreamcast/{yard.h,yard.c,yard_pvr.c,menu.h,adapter_test.c}; existing ROM navigation fixtures as needed, with no relaxed thresholds.

**Interfaces:** Consume shared campaign API and platform storage hooks. `yard.story==2` denotes campaign;1 remains the original story and0 freeplay. Call begin before launch, complete on first done edge, resume on completed exit, suspend on unfinished exit. Block mismatched touchscreen job selection in mandatory modes.

- [x] Make the existing pause destination Hub. Use one Yard for free-roaming exploration, contextual residents and the physical dispatch board; campaign, practice and completed ending return there.
- [x] Add progress/objective labels and complete/abort/held-input adapter tests. Restore campaign-earned equipment without adding practice-clear marks.
- [x] Hook storage init/poll, resetting accumulated time after actual I/O without altering simulation/render rates.
- [ ] Verify existing adapters and both handheld platform paths.

## Task5: Integration and delivery

**Files:** README and relevant CI workflow steps; final report and artifacts.

- [ ] Run fresh focused/full relevant tests and independent code review; fix concrete findings.
- [ ] Publish an isolated candidate based on current main plus preserved layered work, then inspect exact-head CI.
- [ ] Build/verify current browser and native deliverables; report remaining DS performance issue explicitly.
- [ ] Recheck main/open PRs, publish verified files and explain the actual playable route.
