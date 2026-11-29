# Browser spring and cloud frame work

The browser spring solver accumulates the four neighbor forces in its original right, left, down, up order. It reads the current tile offsets once and removes the per-tile neighbor scratch dispatch. The active cell order, damping and clamps, integration, fracture scan and 60 Hz scheduling are preserved.

Camera-on views submit only clouds within a conservative pre-shake viewport bound. The bound covers Classic's offset disks and Golden Cels' brush silhouette and underside shading, with room for antialiasing. Visible clouds keep their original order and painter. Camera-off views and title artwork still submit the full cloud list.

The Node regression compared 2,112 complete substep states across authored campaign and contract layouts and adversarial 120- and 360-column scenes. It compared 352,512,000 lattice bytes, fracture masks, support and quiet flags, target reactions, ordered effects and gameplay RNG in the fracture path. A 360-column fixture eliminated 93,600 scratch reads and 93,600 writes over three substeps and reduced lattice offset reads from 609,116 to 453,376. Focused cloud fixtures retained all seven submissions with the camera off, three correct edge/center submissions with the camera on, and zero when every cloud was outside the view.

The warmed Node v24 benchmark pairs complete spring substeps on identical scene and damage inputs. Values are median host microseconds per substep. The timing probe counts particles and suppresses the audio device and event recording.

| Authored scene | Quiet fixture, reference → current | Active fixture, reference → current |
| --- | ---: | ---: |
| Suburban Eviction | 36.90 → 23.53 | 43.87 → 31.16 |
| Landlord HQ, 360 columns | 530.57 → 398.96 | 725.40 → 579.16 |
| Mandex Manor | 162.43 → 121.29 | 254.08 → 201.03 |
| Glass Exchange | 106.63 → 61.31 | 154.81 → 88.59 |

Run `test/run_browser_frame_work_tests.sh` for the deterministic Node checks, add `--benchmark` for the host timing probe, and add `--require-live` to require the full-frame Canvas RGBA comparison. The live gate exercises both art styles, fractional camera boundaries, camera-off views, drift, three backing scales and both world widths. It requires Playwright Chromium and accepts `CHROMIUM_EXECUTABLE` for a system installation. Browser frame rates require a separate real-device measurement.
