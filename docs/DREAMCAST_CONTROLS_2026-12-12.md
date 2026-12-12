# Dreamcast controller checks

In Mandex, select **Start → Aim Response** with the D-pad and press **A** to cycle the response. Press **Start** to resume. The preference lasts until the game closes. VMU data stays unchanged.

## What to try

1. Pull the stick left with a small downward angle. A shallow angle should survive the center dead zone. All settings reach the same maximum power.
2. Hold **R** while aiming and let the stick return to center. The HUD should show **Aim Locked**. Tap a D-pad direction for a small adjustment, or hold to repeat. **A** or **B** launches. Releasing R alone returns control to the stick.
3. To use the unlocked air valve, release R before pressing **Down** to equip and **Up** to seat. Centered stick drift should leave the character seated.
4. On a walk level, hold the stick left and press D-pad Right. The pad should win. Test **A** for jump, **B** for punch and **X** for slam. A fresh left trigger press gives up. Pressing both triggers together for diagnostics should keep the walk active.

## Measurements

The radial mapping ignores the inner 16 counts and reaches full pull at 120. At radius 68 the normalized travel is 0.5. Fine subtracts half of the product of travel and remaining travel. Quick adds the same amount. Horizontal walking starts beyond 40 counts and stops at 28 or less. Both games use the same walking thresholds.

The local KallistiOS disc builds from `432f7bd` were exercised with virtual controller input in Flycast using its built-in BIOS replacement and zero additional frontend stick dead zone. Measurements used the game symbols from each matching executable to read state without writing to it.

| Check | Observed |
| --- | --- |
| Duplex Dilemma, identical horizontal stick tilt | Linear 50%, Fine 37.5%, Quick 62.5%. The HUD truncates to whole percentages. |
| Steady aim | Centering the stick kept the pull fixed. One Up tap changed the vertical component by exactly 1/64. Launch hit the tower. |
| Walk-Up Wreckage | D-pad Right overrode a left tilt. Jump, neutral and punch reached the walking controls. |
| Gastronomical Horrors | D-pad priority and reversal worked. A + X from a fresh market reached Wreck Run at x = 138. Charge reached 36 and the first gate wrapped from x = 670 to x = 79. |

The automated checks in `test/dc_control_test.c`, `test/dc_gamepad_probe.h` and `sequel/dreamcast/adapter_test.c` use host inputs. These tests and the emulator replay do not establish latency, feel or stick wear on physical controllers.

## Analog menu navigation

Return the stick to center after entering a menu or using a button. Tilt past 72 counts to move and hold to repeat. Bring both axes within 36 counts to choose a new direction. The title selector accepts the stronger axis. The pause and settings menus only accept vertical stick movement, keeping the return-to-title shortcut and setting changes on buttons.

To find the new jobs quickly, press **B + D-pad Right** on the title, release the buttons, then tilt up once. The directory wraps from group 1 to **Last Collection**. Tilt left or right to change the job. The controller test enters Pause with a tilted stick, checks Settings and traverses the directory into a new three-tube job.

## Dispatch replay and VMU checks

The packaged Dreamcast disc from `d9febaa` passed all 72 inlet checks in Flycast. The virtual controller also exercised title wrap, D-pad priority, entering pause with a held stick, lock, fine adjustment, all three response curves and walking. The replay used the same stick dead zone and BIOS replacement described above.

With a virtual VMU in A1, controller inputs earned all 72 stars in the 24 dispatch jobs. A fresh Flycast process loaded the 24 completed jobs and 72 stars. Both save files occupied 16 blocks and passed their inner and outer CRC checks. On a separate copy of the card with one byte changed in the newest record, the game loaded the previous 23 wins from the other slot. This checks recovery when one record is invalid. It does not measure physical VMU write time or test removal during a write.
