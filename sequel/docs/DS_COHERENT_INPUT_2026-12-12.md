# DS sequel controller snapshot repair — 2026-12-12

The two recent sequel releases passed browser/gameplay, DS/3DS and Dreamcast compilation, but failed the real DS emulator arcade-entry gate after the long market/bath/wharf/bench playthrough. Both failures ended at market x=32, y=121, frame=32, airborne, rather than the expected wreck area at x=138.

The previous input path samples ordinary KEYINPUT on ARM9 while X/Y/touch arrive from the ARM7 mailbox at scanline 200. With multiple simulation ticks due at once, even one frame of skew can exceed the deliberately short jump/use forgiveness window. This is a plausible cause, not a confirmed trace of the earlier failures. The sequel now opts into packing the ten ordinary buttons into spare bits of the same 16-bit mailbox value as X/Y/touch. ARM9 derives all held and pressed buttons from that snapshot. The original Mandex ARM7 build retains its old behavior. No IPC size, sound ring layout, game rules, jump physics, save layout, or simulation clock changes. The existing emulator acceptance criteria remain intact and a sixteen-frame read-only input/state trace is recorded on failure.

Local standalone C verification with GCC ASan/UBSan checked all 8192 possible button/touch combinations and a four-step held chord. Actual packaged-ROM and full-playthrough verification is pending. No new FPS claim is made from the input fix.
