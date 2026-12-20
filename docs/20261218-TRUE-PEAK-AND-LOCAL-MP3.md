# Audio protection update

This supersedes the sample-only and whole-track MP3 retry description in
20261218-AUDIO-PROTECTION.md. Earlier measurements there describe the previous build.

## Signal paths

* Normal: decoded/resampled audio, listening volume and transport fade, final
  stereo-linked peak safety guard. Safe passages remain sample-for-sample unchanged
  after accounting for fixed latency. The former 90% curve is only a temporary A/B choice.
* Processed: speed/pitch, optional EQ with auto headroom, shared stereo-linked
  protection, listening volume and transport fade. The final guard is bypassed.
* Transformer: shared speed/pitch and protection, with no listening volume or main
  EQ. Normal exports use the same final safety guard at unity listening volume.
  FLAC/WAV receive no export-specific gain reduction or fixed headroom target.

Both processors retain fixed delay when bypassed. Positions and EOF draining
account for both delays. Off is an exact delayed copy. No spectrum analysis,
visualizer profile or visualizer rendering code is changed.

## Reconstruction and transparency

The peak detector uses 8x, 64-tap Blackman-windowed sinc interpolation, in addition
to direct sample peaks. This is a practical reconstructed-peak estimate, not a
certified BS.1770 implementation or a guarantee about all DAC reconstruction filters.
An independent 96-tap Lanczos, 32x reference checks tones and protected output.

Protection uses 5 ms gain smoothing, extra delay for the reconstruction kernel,
linked stereo gain and a 50 ms release. It only engages for a measured over.
During an engagement its target has 1% margin for gain modulation; it does not
apply a permanent margin to safe passages. The reference test initially exposed
high-frequency under-reading with a 32-tap filter. Increasing to 64 taps fixed the
failure without relaxing the reference tolerance.

## EQ

Auto headroom is on by default, with a saved toggle. It evaluates the combined
response of the actual ten peaking filters on a dense logarithmic grid on the
control thread. It applies one pre-EQ gain, smoothly, to leave room for that boost.
This preserves the EQ response shape, at a lower overall level. It is a practical
frequency-response allowance, not proof against every filter transient. Shared
protection remains the backup. EQ is still excluded from Transformer export.

## MP3

The miniaudio MP3 implementation explicitly enables MA_DR_MP3_FLOAT_OUTPUT.
Its default internal s16 output would otherwise clip and quantize before returning
float samples, hiding real codec overs. A deliberately hot MP3 regression requires
unclipped samples above 1.0 and non-s16 precision from the public decoder.

Each encode is decoded and checked at the saved sample rate, including estimated
intersample peaks and the filter tail. The decoder consumes the LAME tag's encoder
delay and padding. The decoded frame count must match the PCM exactly. An impulse/
burst regression also checks alignment by correlation, rather than trusting a count.

If necessary, a shared stereo correction envelope covers only measured problem
regions, with 20 ms hold and 30 ms smooth shoulders. The map has 128-frame nodes
and smooth interpolation. Each retry renders from the original source and original
processing, never from a previous MP3. There is no whole-track attenuation.

Bounded limits: six encodes, no local correction deeper than 3 dB, at most half the
recording affected, and no more than 0.25 dB energy-level reduction. These are
application transparency limits, not claims of inaudibility. Failure publishes no
file and offers FLAC or return to editing. No reduced-quality fallback is silent.
The successful result logs attempts, affected fraction, deepest local gain and
energy-level change. MP3 remains lossy and is not promised to match FLAC bit for bit.

16-bit WAV/FLAC use independent-channel TPDF dither at final quantization. 24-bit
output is not dithered. LAME bitrate/quality rules and excluded input formats remain.

## Controls and diagnostics

Existing saved per-mode A/B switches and method are retained. Normal Safety Guard
and EQ Auto Headroom are additional saved switches, both on by default. The Normal
A/B switch remains off by default. Engagement counts are collected without callback
logging or allocation and logged periodically from the controller and at shutdown.

## Validation

The concurrent seek regression continues checking every stable callback for any
superseded positive PCM. Repeated seeks can keep the new fixed lookahead empty;
a bounded settling phase now additionally requires a fresh correct block after
the final command. It does not relax the stale-audio assertion or retry a failed
case until it happens to pass.

Release validation passed all 27 CTest suites in 56.50 seconds. File-limit lint and
git diff whitespace checks passed. Automated settings interaction and WARP rendering
were covered; manual inspection was blocked because the desktop helper could not
discover the isolated test window.

Full processed exports of the local 22 MP3 completed with 12,040,488 frames each:

* FLAC: estimated true peak 0.998660445, no hard-clipped samples or read errors.
* MP3: estimated true peak 0.999888778 after four encodes. Local correction affected
  5.142% of frames, deepest gain 0.954717, energy-level change -0.008416 dB.
  Whole-track encoding gain stayed 1.0. No hard-clipped samples or read errors.
* Live processed playback versus FLAC: maximum sample error 5.96046448e-08,
  consistent with 24-bit output rounding, and zero underruns.

The source file remained unchanged, SHA256:
11df4c43bc111760df2cfd3f43f6894458ebf6e188dd2bbd72a6915af27ee249.
Authoritative probe log: build/scratchpad/verify-22-floating.log.

## Manual UI follow-up

Manual desktop checks subsequently completed using a separate preferences directory
and a separate copy of 22. Both comparison methods selected correctly. Normal Safety
Guard and EQ Auto Headroom toggled, saved, and remained off after restarting the
test instance; the test defaults were then restored. Transformer preview progressed
in Processed and Original modes. Preset slider transitions, trim expansion, the
unsaved-changes dialog, format choice, Cancel returning to the unsaved dialog, and
Keep Editing returning to Transformer were inspected without finding a new defect.
The rare MP3 correction-limit fallback was not forced manually; its processing
limits remain covered by the automated checks.

The desktop issue was primarily desktop isolation: sandbox-launched test windows
were absent from the interactive helper inventory. Unsandboxed process inspection
confirmed the existing interactive Vaporwave handle was still valid, so the initial
claim that the inventory itself was stale was too strong. Restarting the JS runtime
and native helper alone did not resolve the mismatch. Launching the isolated test
on the interactive desktop and explicitly activating the freshly returned target
before capture restored reliable targeting and UI input. Future manual tests should
use that launch procedure, preserve VAPORWAVE_DATA_DIR and VW_NOREG isolation, and
select only handles returned by the desktop API.
