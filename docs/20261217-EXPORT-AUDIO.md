# Export Audio

Export Audio is a separate native dialog reached from Track Information. Its
preview owns an independent AudioEngine, pauses main playback when used, and does
not write the player's queue, presets or visualizer settings.

Saved playback presets and custom speed/pitch use the existing Signalsmith DSP.
Waveform handles and timestamp fields select the source region. Normal exports
bypass time stretching; processed exports compensate processor latency and emit
the selected duration divided by speed. Preview can compare original/processed
audio, loop the selection and play the saved copy.

The fixed two-column editor has optional trimming, a time ruler, playhead timestamps,
zoom, opposite-side start/end controls and explicit selected/output durations.
Opening the current track hands off its position and playing state to the preview.
Original/Processed comparison changes ramped DSP parameters without seeking or
flushing the running decoder. Saved preset values define the slider reset baseline;
preset changes animate the sliders.

Save New Copy opens a format choice. FLAC/WAV sources can keep their original
format or use MP3 for a smaller file. MP3 can keep MP3 or use FLAC. Other eligible
inputs use FLAC because no original-format encoder is bundled for them. There are
no format, bit-depth or quality controls in the editor. WAV/FLAC retain source PCM
bit depth; MP3 uses CBR at the source bitrate when known (320 kbps for other sources).
AAC, ALAC and M4A inputs remain excluded. Closing unsaved edits offers Save New
Copy, Keep Editing or Discard Changes; successful saves establish the clean state.

Export runs off the UI thread. It writes to a uniquely reserved scratch file in
the chosen destination directory, finishes encoding and metadata, checks the
source's size/modification time and publishes without replacement. Failure or
cancellation removes the scratch file. Existing destinations are rejected.
Metadata is copied; MP3 and FLAC preserve supported cover images. ReplayGain and
old duration values are removed. Timestamped text lyrics are omitted after
trimming or speed changes; plain lyrics remain.

Stable dependencies are LAME 3.100 and libFLAC 1.5.0. Upstream sources are
unmodified. LAME is a replaceable DLL built only from the encoder components.
The release and packaging rules include corresponding source archives, notices,
LGPL text and a standalone LAME CMake build. Application code remains BSD
3-Clause. See `assets/licenses/lame-BUILD.txt` for replacement instructions.

The accompanying UI fixes dim only the playback-preset editor beneath its
discard confirmation, compare FX reset controls against the selected saved
preset, and narrow the repeat glyph while retaining its motion and arrow layout.
The main FX Studio spectrum visualizer is unchanged.

## Verification

The final Release build passed all 25 CTest suites, including export coverage for
seven WAV, FLAC and MP3 output configurations, exact normal trim samples,
processed pitch/duration, short selections, metadata, cancellation, source
preservation and refusing existing destinations.

Manual checks used isolated preferences. Preview playback, original/processed
comparison, presets, trimming, export progress and saved-copy playback worked.
A three-second network MP3 selection exported at 0.90 speed to a 3.333-second
24-bit FLAC with title, artist, album, embedded plain lyrics and artwork retained.
The final dialog opens at the top with status and save controls fixed in view;
seeking before first preview playback starts at the selected position.

The preset discard overlay and preset reset indicators were checked in the UI.
The portable ZIP contains the encoder DLL, source archives, licence texts and
standalone rebuild instructions. The standalone LAME DLL rebuild succeeded.

## Exporter redesign verification

The redesigned Release build passed all 25 CTest suites. New coverage checks
saved user presets as exporter reset baselines, intermediate slider-animation
positions, zoomed timeline seeking, the absence of a ScrollView, PCM 8/32-bit
output preservation, and every MPEG frame's nominal CBR setting and sample rate.
The MP3 check reads frame headers because the displayed average includes Info
frame overhead and is not the nominal encoder bitrate.

Desktop checks used isolated preferences. Opening the playing track paused the
main player at 0:18 and continued in the exporter at that source position.
Optional trim controls, ruler, endpoint alignment, preset selection, unsaved-change
confirmation and both format-choice wordings were checked. A scratch 24-bit FLAC
was exported through the MP3 choice; its output frames are 320 kbps at the original
44100 Hz. Saved-copy playback worked, and closing after saving returned to Track
Information without another unsaved-change prompt. The portable package was refreshed.

## Transformer interaction pass

The editor is titled Transformer. Its waveform now carries a measured RMS energy
silhouette with a faint peak envelope, using the same bounded source-time bins.
There is no automatic gain normalization. Geometry is cached after viewport
changes, reducing steady-state waveform drawing to two paths. Preview frames use
the display-paced frame loop instead of a 30 ms timer while playing.

Trim controls and Loop Selection reveal and collapse together. Trim-disabled
preview never loops. Zoom interpolates the source-time viewport; handle and
playhead drags capture the pointer and keep a fixed mapping through the gesture.
Zoomed boundary handles remain accessible at the viewport edges. Start and End
fields use centred native text. Preview includes the shared volume icon, mute
restoration and animated volume clicks. The duplicated timestamp and technical
summary are removed. Exporter choice buttons and effect slider clicks animate.
These slider animations are opt-in and do not change FX Studio's spectrum.

The unsaved-changes prompt and format choice reuse the same popup instance,
keeping the backdrop and Transformer-only dimming intact. Cancel from the format
choice returns to the unsaved-changes prompt when that is where saving began.

Desktop verification for this pass used the isolated player-polish preferences and
scratch executable copy. The final content-sized layout was checked with trim
both disabled and enabled, including the centred time fields. At 4x zoom, dragging
a boundary changed Start to 1:23.598; dragging the playhead independently sought
to 1:46.390 without changing that boundary. Preview mute reached zero and restored
0.8. A preset screenshot captured intermediate speed/pitch values on their way to
1.25x. The confirmation-to-format transition retained the same popup, and Cancel
returned to Save Your Changes. The main FX Studio visualizer was not modified.

The final content-sized Release build passed all 25 CTest suites (38.10 seconds). The portable ZIP executable hash matches the final Release executable.
