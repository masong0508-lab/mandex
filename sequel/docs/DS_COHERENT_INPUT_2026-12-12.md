# DS sequel controller snapshot repair — 2026-12-12

The two recent sequel releases passed browser/gameplay, DS/3DS and Dreamcast compilation, but failed the real DS emulator arcade-entry gate after the long market/bath/wharf/bench playthrough. Both failures ended at market x=32, y=121, frame=32, airborne, rather than the expected wreck area at x=138.

The previous input path samples ordinary KEYINPUT on ARM9 while X/Y/touch arrive from the ARM7 mailbox at scanline 200. With multiple simulation ticks due at once, even one frame of skew can exceed the deliberately short jump/use forgiveness window. This is a plausible cause, not a confirmed trace of the earlier failures. The sequel now opts into packing the ten ordinary buttons into spare bits of the same 16-bit mailbox value as X/Y/touch. ARM9 derives all held and pressed buttons from that snapshot. The original Mandex ARM7 build retains its old behavior. No IPC size, sound ring layout, game rules, jump physics, save layout, or simulation clock changes. The existing emulator acceptance criteria remain intact and a sixteen-frame read-only input/state trace is recorded on failure.

Local standalone C verification with GCC ASan/UBSan checked all 8192 possible button/touch combinations and a four-step held chord. [The packaged DS ROM on 48e0375](https://github.com/masong0508-lab/mandex/actions/runs/48980784402/job/150654448104) passed the full DeSmuME playthrough. The unchanged A+X check reached area 4 at x=138, then charging, steam flight, demolition and the first gate all passed. A clean local rebuild repeated that result and measured 120 simulation ticks in 120 refreshes. This confirms the observed repair in the emulator. The previous failures did not capture enough data to prove the cause.

## Background transfers and input polling, 2026-12-13

The first build with DMA background restoration kept flipping pages in DeSmuME while the ARM7 poll counter stopped at 5. The market character stayed at x=32 while Right was held. A transfer just after the page swap can span scanline 200. Both games now poll at line 190, before vertical blanking. The sequel still packs all controls into a single coherent sample.

The packaged ROM test reads the ARM7 counter once per refresh and checks the character's horizontal and vertical movement during the market benchmark. Page flips alone cannot establish that walking and jumping work. The full playthrough also exercises touch, restart and A+X entry into Wreck Run.
