# Trial Enemy Parity Implementation Plan

> **For agentic workers:** Use superpowers:executing-plans to implement this single repair with a fresh whole-branch review.

**Goal:** Make native Trial enemies match the authored browser encounters, including starting health.

**Architecture:** Translate MXTRIAL1 packed enemy kinds at the native decoder boundary. Retain the runtime enum, generated pack, map geometry, level IDs, and save representation. Extend the existing pack gates, which already run in host CI and ROM packaging.

**Tech Stack:** C99 shared core (float and fixed point), JavaScript browser pack tests, GitHub Actions builds.

**Spec:** `docs/ORIGINAL_MANDEX_PR_INVENTORY_2026-11-29.md`, decoded-enemy mismatch, and `AGENTS.md` integration requirements.

## Global Constraints

- Start from main `34293a10776e4844d8f15c1a1c1d1424db3cae52`.
- Preserve existing campaign, art, save compatibility, and platform features.
- MXTRIAL1 code 6 means healer (1 HP); code 7 means boss (3 HP).
- Native `LK_BOSS` and `LK_HEALER` values stay compatible with their existing consumers.
- Integrate only after relevant checks pass on the exact branch head, then verify main and the all-port package.

## Review Focus

- The seven private city sectors must use the same correct translation as public Trials.
- Shield and other enemy kinds must retain their authored behavior and starting health.
- Placement, patrol range, and target ordering must survive decoding.
- Public `mx_load` must construct the correct healer and boss, not just a test-only decoder path.
- Story encounters, relay/finale transitions, and old saves must continue to pass existing gates.

## Task 1: Correct native packed enemy decoding

**Files:** Modify `core/mx.c`, `test/native_trial_pack_test.c`, `test/trial_pack_test.js`, and the inventory's mismatch status.

**Interfaces:** Existing `build_trial(MxWorld *, int)` consumes MXTRIAL1 records and constructs runtime targets through `tgtr`. No public interface or data format changes.

- [ ] Extend the native pack test with independent authored-kind and HP expectations for every target; retain geometry/count checks. Add real `mx_load` examples for zero-based levels 180 and 203.
- [ ] Extend the browser pack test to compare complete decoded target records, including semantic kind, against authored records.
- [ ] Run native float and fixed tests before the fix; require failure on the swapped kind. Run browser pack test; require success.
- [ ] Translate packed 6/7 to `LK_HEALER`/`LK_BOSS` before calling `tgtr`; leave other kinds unchanged.
- [ ] Re-run both native modes and browser pack test; require success. Update the audit to distinguish the historical finding from the repair.
- [ ] Run the host suite with `MX_SWEEPS_IN_MATRIX=1`, matching CI; exhaustive physics runs in its existing matrix. Obtain fresh review of the complete diff.
- [ ] Commit and open a short-lived PR; verify its exact-head CI, merge, then verify main's CI and all-port ROM artifact source/hash.

## Execution Notes

This is a correction to the already documented authored format, not a new campaign design. Investigation reproduced the same wrong kinds and HP through real native/browser decoders in both math modes. The baseline pack tests passed despite the defect. A sibling worktree isolates this pass without adding unrelated ignore rules to the repository.
