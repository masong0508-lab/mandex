# Furnished Buildings Implementation Plan

> **For agentic workers:** Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task by task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Furnish the existing walkable city with coherent, finite physical objects that remain destroyed.

**Architecture:** Build furniture from the existing members and attach a small fixture descriptor and support graph. Extend member lifecycle and target selection without replacing mission physics. Keep static furnishing work out of the active solver.

**Tech Stack:** JavaScript simulation and WebGL2, Node host tests, Python/GLES shader validation, existing C/WASM and console release pipeline.

**Spec:** `docs/superpowers/specs/2026-12-13-furnished-buildings-design.md`

## Global Constraints

- Maximum 48 components per noncore bay and 8 roof equipment components per top core bay.
- Maximum 768 active members; no rigid members allocated by impacts.
- Preserve stair core, the bypass near across=-1.68, and front/back landing connections.
- Preserve immutable surface coordinates and all six mission objectives.
- Persist changes within a run through the existing settlement cache.
- Browser implementation; report native feature scope accurately.

## Review Focus

- Rotated/front-reversed buildings: furnishings and circulation must rotate with the plan.
- Upper-floor and roof support loss: objects must fall and sleeping objects must wake.
- Repeated impacts and streaming: spent parts must never return or multiply.
- A saturated active pool: settle on surviving support without street-level teleportation.
- Detached furniture far from its original bay: targeting and drawing follow the piece.

## Task 1: Room inventory and physical geometry

**Files:** `sequel/web/salvage.js` (`makeMembers` and `yardFurnishRoom`), `sequel/web/market_art.js`, `sequel/test/yard_furnishings.js`.

**Interfaces:** `part(...)` returns a member; `yardFurnishRoom(b,g,part,top)` populates `b.fixtures`, `b.roomName`, `m.fixture`, optional `m.supports`.

- [x] Write layout tests for distinct room types, finite inventory and support graph validity.
- [x] Confirm the baseline lacks the requested inventory.
- [x] Implement deterministic physical furniture assemblies and roof fittings.
- [x] Render actual components, skip terminal pieces, preserve anchors and detached-piece culling.
- [x] Verify navigation across front directions and rotated buildings.

## Task 2: Finite physical lifecycle

**Files:** `sequel/web/salvage.js` (member lifecycle, targeting, damage and support); `sequel/test/yard_furniture_physics.js`.

**Interfaces:** Existing `trace()`, `pulse()`, `step()` remain public gameplay inputs. Fixture components carry the descriptor from Task 1.

- [x] Reproduce untargetable loose furniture, upper-floor sleep leakage and unsupported fixed furniture.
- [x] Add bounded fixed/loose/rest/spent progression and support release.
- [x] Keep loose furniture targetable until spent; avoid duplicate break effects or rewards.
- [x] Sleep on upper floors and preserve support during active-pool eviction.
- [x] Verify support failure, repeated hits, inventory conservation and streaming persistence.

## Task 3: Reactive crowds and physical side viaduct

**Files:** `sequel/web/salvage.js` (`yardPopulation`, side viaduct construction and support), `sequel/web/market_art.js`, `sequel/web/market_gl.js`, `sequel/test/yard_reactions.js`, `sequel/test/yard_rail_approaches.js`.

**Interfaces:** `population.react(point,kind,strength)` reports furnishing, structure or impact events to at most 12 coalesced queue slots. `world.railApproaches` holds finite `supports`, `spans` and `parked` body arrays.

- [x] Reproduce unresponsive side columns and missing destruction-reaction API.
- [x] Replace the static side viaduct with support-dependent physical bodies.
- [x] Add visible startle, escape, investigation, sight-based pursuit and hazard overrides.
- [x] Verify 30/60/120 Hz behavior, event expiry, occlusion, independent supports and unchanged mission objectives.

## Task 4: Integration and release

**Files:** `sequel/web/midnight.js`, `.github/workflows/gastronomical-horrors.yml`, release docs.

- [x] Add concise room/object feedback to the existing prompt.
- [x] Run furniture tests, existing yard damage, normal-map and motion/shader tests.
- [x] Review production-rendered furnished and destroyed views, including mobile render profiles.
- [ ] Repack the standalone HTML using the verified engine; publish only intended source paths on current main.
- [ ] Run relevant CI, verify package hashes and exact build revision, and deliver the playable build and visual evidence.
- [ ] Recheck open pull requests and report any remaining verification accurately.
