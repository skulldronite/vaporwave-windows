# Background exports and control motion

Export ownership now belongs to `ExportJobs`, independently of Transformer and its
modal stack. Starting a copy snapshots the options, closes the modal stack and
returns preview playback to the main player. The source file remains unchanged.

The status strip below search shows export progress, cancellation, completion and
errors. Only one export may run at once. An MP3 protection failure retains a FLAC
retry action and the original export options. Dismissed completion messages stay
dismissed across polling.

Closing Transformer returns the preview's source position and playing/paused state
when it owns the current track. A changed track or a separate main-player seek
prevents an old preview from overwriting the user's newer playback choice. Main
tempo, pitch, EQ and listening volume are preserved.

Tempo/pitch drag and keyboard targets update immediately while the displayed thumb
animates. Linked controls animate together. EQ input and presets animate their
thumbs, numeric readouts and selected icons. EQ icons retain their size and glyph
opacity while pressed. The numeric EQ run stays centered above its slider; the
sign sits independently to its left.
Zero is formatted as `0.0`, never `-0.0`.

The new SliderRow behavior is opt-in for tempo/pitch controls, including the preset
editor. Existing visualizer tuning rows retain their prior behavior. The main FX
Studio visualizer and audio protection algorithms were not changed in this batch.

## Verification

- Release build and all 27 CTest suites passed.
- Subsequent focused UI checks passed after limiting row animation scope.
- Final export and FX motion suites passed after the progress-strip layout fix.
- A full background export of the original 22 at 0.85 speed/pitch produced a
  273.027-second FLAC with zero clipped samples. The source SHA-256 remained
  `11DF4C43BC111760DF2CFD3F43F6894458EBF6E188DD2BBD72A6915AF27EE249`.
- Regression coverage includes independent export completion, cancellation, failure,
  immutable option snapshots, progress completion/dismissal, stepped input target
  accumulation, rendered digit transitions and fixed numeric pixels when a sign
  appears.
- Manual checks used an isolated library containing 22. Seeking in Transformer and
  closing returned main playback to the new position. Pausing preview and closing
  preserved the paused state and source position. Linked drag/arrow input and EQ
  preset/drag/arrow input were checked in FX Studio.
- The native Windows save picker was not exposed reliably by the desktop capture
  helper. Its final manual confirmation could not be completed through that helper.
  The progress-strip lifecycle is covered by the automated UI test.

## Numeric typography correction

The per-character cells were replaced with the original DirectWrite text layout,
restoring the native font, weight, baseline and compact spacing. EQ magnitudes
are centered independently of their signs, including double-digit magnitudes.

Readouts now update instantly using native text rendering, including their signs.
The experimental morph animation and its mask rendering were removed at the user's
request. Slider thumbs retain their smooth movement independently of the readouts.

This correction is limited to the numeric readouts. The main FX Studio visualizer,
its tuning controls and audio processing are unchanged.

Regression checks compare completed readouts pixel-for-pixel with native labels,
verify stationary numeric pixels with signs, check double-digit centering,
and confirm that digits and signs update immediately with no delayed motion.
Manual checks used the isolated 22 library in FX Studio and Transformer.
