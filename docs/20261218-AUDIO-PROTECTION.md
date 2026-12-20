# Shared playback and export protection

Historical build notes. The current design and validation supersede these details:
[Audio protection update](20261218-TRUE-PEAK-AND-LOCAL-MP3.md).

Normal playback defaults to protection off. At unity speed/pitch with no effective
EQ gain, the decoded samples bypass both Signalsmith and the former 90% soft
clipping curve. Listening volume and transport fades remain intentional changes.
Returning from processing to unity uses a short crossfade, then the raw path.

The shared AudioProtection processor has a fixed 5 ms delay in every comparison
mode so switches do not change alignment. Off is a delayed exact copy. Legacy
retains the original 90% tanh curve, now before listening volume rather than after
it. It compares the curve, not the historical volume-dependent signal chain.

Peak protection uses a monotonic stereo peak window, a finite gain attack ramp,
and a 50 ms release envelope. It applies one common gain to both channels. The
ceiling is 0.999999, not 0.9. Valid samples below the ceiling pass unchanged when
no preceding excessive peak is still releasing. Processing allocates no memory
on the audio callback. This is sample-peak protection, not a certified oversampled
true-peak limiter or a guarantee about every DAC's reconstruction filter.

Playback and offline processing share the protection implementation, the source
frame clock, and Signalsmith's default stereo configuration. Protection precedes
listening volume. Offline output discards startup latency and drains the delayed
tail, preserving exact output frame count. Different device/output sample rates
can still produce different resampling and processing results. Startup fades and
live parameter transitions are playback-only behavior.

Temporary settings select Legacy or Peak protection and independently enable it
for Normal, Slowed, Mellow, Rush, Nightcore and Custom/EQ. Saved preset values are
used to identify modes. Normal is off and the other switches are on by default.
The switches and method persist. Bypass intentionally permits excessive peaks;
integer file formats still require clipping such values and report that outcome.

Transformer snapshots the same configuration when saving and updates its preview
configuration live. It exports speed/pitch effects, not the main player's EQ.
Therefore playback/export comparisons must have EQ off. Existing visualizer
analysis, profiles and rendering are not changed.

Protected MP3 exports are decoded and peak-checked after encoding. If lossy
encoding introduces overshoot, encoding is retried with measured constant
headroom. A copy that still fails after bounded retries is not published. Any
additional level adjustment is reported in Transformer. FLAC/WAV do not receive
that MP3-specific adjustment.

## Real-track verification

The local 22 MP3 was exported in full at 0.85 speed and 0.85 pitch. Both copies
decode to 12,040,488 frames at 44,100 Hz without read errors or hard-clipped input
samples. The FLAC peak is 0.999999046 with no additional level adjustment. The
MP3 peak is 0.996032715 after measured encoder headroom of 0.960400 (about 0.35 dB).

Headless playback of the original at those settings and the same sample rate
matches the decoded processed FLAC within 5.96046448e-08 after the startup fade
and fixed latency are accounted for. The comparison had zero underruns. The
original source SHA-256 remains
11DF4C43BC111760DF2CFD3F43F6894458EBF6E188DD2BBD72A6915AF27EE249.

Signalsmith infers source positions within each processing call, so different
callback block sizes can produce small waveform differences. The sample-level
regression compares matching call boundaries at both 480 and 1024 frames, without
relaxing its error bound. This is not a cross-device bit-identical-output claim.


Final Release validation: all 26 CTest suites passed (48.02 seconds), including
audio protection, seek/audio engine, processed exports, settings persistence, and
settings rendering/interaction checks. The desktop helper could not enumerate
the isolated live app window, so a manual visual inspection was not completed.
The final portable ZIP was regenerated from the tested Release executable.

