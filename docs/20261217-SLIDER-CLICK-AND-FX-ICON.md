# Player slider click motion and FX icon headroom

Checkpoint before this batch: `9bd39c4`, authored with the existing repository identity and no co-author attribution.

The five-bar playback FX icon now uses an icon-only soft-shoulder gain curve. Quiet measurements remain short, moderate measurements use more height, and maximum input leaves four percent headroom. Audio analysis, FX Studio visualizer rendering, profiles and tuning are unchanged.

Player seek and volume sliders opt into 120 ms click motion. The underlying value is delivered immediately; existing seek commit behavior is retained. A decaying presentation offset allows the seek destination to keep moving with playback during the transition. Repeat clicks restart from the current visible position, while dragging and keyboard/wheel input remain direct. Track changes cancel seek click motion. Mute transitions retain their existing 200 ms duration and begin from the current visible volume.

All other sliders keep their existing behavior because click motion is disabled by default.

Validation:

- Release build succeeded. Final application link: `build/20261217-slider-click-build2.log`; final test executable: `build/20261217-slider-click-build3.log`.
- All seven FX motion cases passed, including click interpolation, immediate callbacks, repeat-click continuity, polling during motion, direct dragging, and unaffected default sliders. A test-clock mismatch was corrected: animations start on the real monotonic clock, so repeat-click tests must not start while their simulated frame clock is ahead of real time. No assertion was weakened.
- Full CTest validation: `build/20261217-slider-click-tests-final.log`.
- Native GPU UI checked in an isolated data folder: mini and full player seek clicks, backward seek, volume clicks, direct seek dragging and live five-bar icon response.
- Main visualizer and audio analysis files have no changes in this batch. Changed-file size checks and `git diff --check` passed.
- Reopened the release with normal preferences. Its log confirms 1,668 cached tracks loaded immediately and zero tracks parsed fresh during the normal startup folder check.

