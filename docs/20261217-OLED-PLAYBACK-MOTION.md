# OLED and playback motion polish

Dark and System-dark now use the previous OLED black surfaces, retaining raised gray panels. Light and Windows high contrast remain supported. The OLED toggle and persisted OLED field have been retired; older preferences can still be loaded.

The intro retains its lettering, duration and skip controls. Its rapid dark pulses are replaced by one smooth shimmer with an eight percent brightness dip.

Both playback seek sliders now draw at animation frame cadence. Their presentation clock advances between audio callback positions, gently corrects drift, and resets for seek revisions, track changes, pause and loading. Extrapolation is bounded during device stalls. Transport position and lyric timing still use the audio engine directly.

Mute and unmute animate only the displayed volume fill and thumb for 200 ms. Audio muting and restoration remain immediate. Direct slider interactions cancel the animation.

The two five-bar FX icons share one sample and envelope per frame. Each broad group now uses RMS across the existing 24 measured levels rather than the highest level. A nonlinear display curve replaces the square-root lift, retains quiet detail, and leaves 12 percent headroom. The main visualizer and its tuning are unchanged; no additional FFT is introduced.

Validation:

- Release x64 build succeeded, log: `build/20261217-oled-motion-build.log`.
- All 24 CTest suites passed in 39.76 seconds, including the new playback presentation checks and existing audio seek synchronization tests. Log: `build/20261217-oled-motion-tests.log`.
- Native GPU UI checked using isolated preferences: black dark appearance with the old OLED preference disabled, removal of the OLED switch, Light mode, both player layouts, mute/unmute intermediate fill states, immediate seek positioning, paused progress and five-bar height differences.
- Intro shimmer bounds and timing were checked in source; a screen recording of the short intro was not captured.
- Changed motion files pass size limits; `git diff --check` passes (existing context.txt line-ending warning only).

