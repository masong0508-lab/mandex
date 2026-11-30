# Cross-port control and visual feedback
Base: c355e573afb4fdb5987239cd17785692c6454c5c

Original MANDEX: the browser attack arc now takes its width from the latched running-punch state, matching the actual 13/18-pixel half-width and the native shared core. The regression checks both directions, speeds, grounded/airborne and all turn phases, including velocity changes after the strike.

Gastronomical Horrors: all four ports share a six-tick pre-landing Jump buffer and a short ledge grace window, consumed by one jump. Holding the button does not repeat; the charge, ladder, steam and reset paths clear the counters. A three-clue HUD reflects actual visit flags without changing campaign gates. Fully invisible lines, disks, sconces, windows and mirrors skip work; existing scene artwork and invitation timeline remain untouched.

Local original browser production-source harness: {"checks":12170,"oppositeTurns":48}.
New sequel host and render checks are registered in the existing CI. Full repository compilation, browser/emulator playthrough and measured frame rates require CI verification; no new ROM availability or device speed claim before that verification.
