# Seek synchronization

The intermittent `audio-engine/position-holds-seek-target` failure was a real engine race. The original test remains unchanged, including its assertions and deadlines.

Previously the decoder wrote the epoch's seek ID, ring boundary and base position into independent atomics, then incremented an epoch counter. An acquire read of that counter protected an already-published epoch, but did not prevent the callback from observing partially written metadata for the next epoch. It could acknowledge the newer seek while consuming the older segment.

A diagnostic copy of the old decoder was paused after writing the second seek ID but before publishing its new boundary and base. The source used position-coded synthetic PCM through the production headless playback engine: positive samples before one second and negative samples afterwards. With a latest target of 3 seconds, the old engine reported 0.51 seconds and output mean PCM +0.249931, proving both incorrect position reporting and stale audio output. The diagnostic pause exists only under `build/scratchpad/seek-race`, never in production.

The fixed decoder publishes the generation, ring start, base position, seek ID, load serial and EOF boundary as one versioned atomic snapshot. The callback makes one bounded read attempt, without locking, waiting, allocation or retry loops in the snapshot reader. It only acknowledges the seek represented by that coherent snapshot. A pending newer seek/load suppresses older audio, and a command arriving during DSP processing discards that obsolete output block before publishing its position, spectrum or completion. EOF updates retain their generation, so a previous segment's EOF cannot end the next one. End notifications carry load/seek identities; the callback no longer changes the UI's playing intent on behalf of an obsolete segment. Transport counters reset on engine reinitialization.

Under the same diagnostic pause, the fixed engine reported 3 seconds, emitted silence while the publication was incomplete, and then output the correct negative PCM after the decoder resumed. No incorrect old-segment audio escaped. These checks use the same render callback as device playback, without sending diagnostic sounds to the user's speakers.

New permanent tests decode real position-coded WAV files, exercise 200 rapid seek pairs and 250 pairs concurrent with rendering, and verify snapshot coherence under 100,000 publications. They check actual output samples independently of the position getter. The original regression is retained verbatim.

The new rapid-seek stress test initially shared an eight-second deadline across all 200 pairs. During a full optimized build it exhausted that aggregate budget at pair 186, without reporting stale audio, a stopped transport or a false completion. Each seek now has its own five-second deadline, as in the original regression. The sample assertions and all 200 iterations remain in place. The original regression's code, assertions and timing were not altered.

Final validation passed:

- Native audio suite: 50 repetitions, zero failures. Includes the original regression, 22,500 rapid/concurrent seek pairs and five million snapshot publications.
- Optimized x64 Release build succeeded. All 24 CTest suites passed in 43.51 seconds, including the expanded audio-engine suite in 7.73 seconds.
- Clang-format, source limits and diff whitespace checks passed. The original seek regression was compared against Git HEAD and remains byte-for-byte unchanged.

Evidence: `build/20261217-seek-race-baseline.log`, `build/20261217-seek-race-fixed-probe.log`, `build/20261217-seek-diagnostic-stress.log`, `build/20261217-seek-final-stress.log`, `build/20261217-seek-sync-final-build.log` and `build/20261217-seek-sync-final-tests.log`. No production diagnostic hooks, new dependencies, Android changes, commit or push.
