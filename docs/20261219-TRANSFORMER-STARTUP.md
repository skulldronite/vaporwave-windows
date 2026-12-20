# Transformer startup and permanent limiter-only EQ

Transformer no longer opens a WASAPI device or warms the stretcher on the UI
thread. Preview preparation runs on a background task that owns its audio engine.
Closing while device initialization is pending does not wait for that work.
Preview failures leave existing main playback running.

For the currently playing source, main playback continues while the preview
opens and buffers. A short source-time lead lets the paused preview prepare
before the main player reaches the handoff point. Slow loads are rescheduled
rather than pausing into missing PCM. An explicit seek overrides the automatic
handoff. Existing short pause/play ramps remain in use. Separate device queues
still prevent a promise of sample-perfect switching on every output device.

Waveform analysis publishes real peak/RMS data after its first decoded block,
then at most every 80 ms. First data fades in; no synthetic waveform is shown.
A process-local LRU holds eight complete envelopes, about 512 KiB. Cache identity
includes source path, size, modification timestamp, and track duration. Cancelled
or changed-in-flight sources are not cached.

Track Info names its export action Transformer, including its tooltip and
accessibility name. The temporary EQ Comparison card, Automatic Headroom choice,
and persisted eqLimiterOnly preference are removed. Production EQ uses limiter
protection without automatic pre-attenuation. The internal reference path stays
available for audio regression comparisons only. Normal playback routing, Normal
overshoot guard, processed protection before listening volume, export protection,
and the main FX Studio visualizer are unchanged by this batch.

Regression coverage includes silent paused-preview buffering, seek readiness,
processed start without missing PCM, progressive waveform delivery, cache reuse,
timestamp invalidation, cancellation, retired preference removal, and absent
comparison controls. Release build and all 27 CTest suites passed (108.50 seconds). One old analyser
subscription test initially expired its own supposedly active subscriber during
a slow run. The test now refreshes that subscriber each iteration, just as an
active UI does, while retaining its independent inactivity/expiry assertions.
No analyser or main FX Studio visualizer code was changed for that test fix.

The 22 probe measured first waveform publication at 9.3 ms, complete analysis at
6952.7 ms during a busy build, and a cached lookup at 0.31 ms. A +12 dB 64 Hz EQ
boost with the permanent limiter-only policy had peak 0.99000001, RMS 0.282164,
168584 protected frames and zero underruns. A four-second Slowed FLAC retained
the chosen title and artist and reported zero clipped samples.

Manual desktop checks used isolated preferences and a copy of 22. Opening from
Track Info while the song played showed early partial waveform data; subsequent
observation confirmed the main player paused and preview playback advanced.
Reopening displayed the complete cached waveform. The Transformer action's
accessible name/description and absence of the comparison controls were verified.
The original MP3 SHA-256 remained
11DF4C43BC111760DF2CFD3F43F6894458EBF6E188DD2BBD72A6915AF27EE249.
Exact device-level handoff gap has not been measured.


A follow-up check exported the first four seconds of 22 with Slowed selected,
without initializing preview audio. Play Copy then prepared its output device
asynchronously and started the saved FLAC automatically. A second playback check
showed the saved-copy playhead advancing with the pause icon visible. The test
copy is build/scratchpad/22-cold-copy-check.flac; original media was not edited.
After this small pending-copy follow-up, the release was rebuilt and audio-engine,
UI appearance, and UI fields suites all passed again (30.82 seconds). The isolated
desktop instance was closed after checking.
