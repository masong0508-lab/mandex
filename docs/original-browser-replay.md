# Original Mandex browser replay

The standalone browser game keeps one recorded attempt in memory. After a win
or loss, choose **Replay** on the results screen or press **X** to watch it. A new
attempt replaces the previous recording. Reloading or closing the page discards
it.

## Controls

| Screen | Keyboard | Mouse or touch |
| --- | --- | --- |
| Results | **X** starts replay | **Replay** above Retry / Next / Menu |
| Replay | **X** cycles 1×, ½×, ¼× speed | Tap the speed button |
| Clip ended | **X** starts the same clip again | **Play Again** |
| Replay or clip ended | **Esc** or **B** returns to the earned results | **Return to Results** |

The replay panel shows elapsed time, score, and landlords remaining. Gameplay
buttons are hidden during playback; live aiming, walking, tools, retry, and
menu input cannot alter the recorded attempt. The two replay buttons fit both
desktop and portrait phone layouts. The results retain their normal actions
and any pending save warning.

## Recording limits and save behavior

The browser tape holds at most **8,192 ordered events** and the first **3,600
fixed simulation ticks (60 seconds)**. Its typed array occupies **256 KiB**;
temporary playback also keeps the earned result world in memory. Recording
stops at the earlier limit and removes any incomplete action tail. Such a tape
is labeled **Partial Clip · First …s** during playback and **Replay Clip** on
the results button. A complete short attempt is labeled **Recorded Attempt**.

Each replay uses the initial level or custom layout, options, gameplay random
seed, and ordered actions from that attempt. Held walking controls and soda
input are recorded at each fixed tick. Slingshot dragging, cancellation, tools,
valve use, launch, dive, walking exit, and sling changes retain their order.
Relay stages continue the same tape. Slower playback consumes the same fixed
ticks less often; it does not change physics time steps.

Playback uses separate statistics and options and suppresses achievements,
progress awards, and save writes. Returning restores the original earned
world, score, and random state. A failed or pending save stays in that state;
replay cannot mark it saved. The tape is never written to localStorage or a
campaign save. It is separate from the native game's replay tape and from the
sequel. There is no clip export, import, or video recording in this feature.
Cosmetic particles, idle gags, audio variation, and camera framing are not a
pixel-identical recording; gameplay randomness has its own replayable stream.

## Validation

`node test/browser_replay_test.js` executes the full standalone script with
only its browser transports replaced. It checks a physically earned win at all
three speeds against every recorded gameplay tick; tools, cancelled aim, jet,
dive, held walking controls, inflation, chugging, real losses, replay restart,
both recording limits, and unchanged earned progress and save data. It also
checks that a relay continuation retains one attempt; that check does not
claim a full relay playthrough. The standard `test/run_tests.sh` gate runs this
test when Node is installed.

`python3 test/browser_replay_live.py --out-dir <evidence-directory>` uses
Playwright and Chromium for desktop (960×540) and phone (390×844) canvas
controls. Set `CHROMIUM` or pass `--browser` to use a particular executable.
Its authored floor-and-landlord fixture earns its clear through pointer input
and production physics. It verifies real mouse/touch replay controls, quarter
speed timing, result restoration, unchanged progress/save writes, layout
bounds, and absence of browser errors. The fixture selects a custom layout;
it does not inject a win, score, destroyed cells, or progress.
