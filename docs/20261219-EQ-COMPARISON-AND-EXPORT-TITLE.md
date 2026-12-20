# EQ comparison and Transformer titles

Settings has a temporary EQ Comparison card with Automatic Headroom (the existing
default) and Limiter Only. The selection persists between launches. It changes
only the existing EQ headroom switch, with its existing short gain smoothing.
Limiter type, protection routing, Normal safety, tempo/pitch protection, export
protection, and the main FX Studio visualizer are unchanged. EQ-off audio follows
the same path in either mode.

The Transformer format prompt includes a Track Title field initialized from the
existing variant suggestion. Typed titles are retained when the prompt or native
destination picker is cancelled. Blank titles show an animated inline message.
The filename and location remain independently editable in the Windows save
dialog. Explicit UTF-8 titles are written to FLAC, WAV, and MP3 metadata without
changing the source tags or the suggested destination filename.

The prompt keeps its existing opening/closing and content transitions. Reusing
the close-save prompt animates the card height to accommodate the title field,
without replacing the shared backdrop. Field focus and typing use the existing
animated TextInput control.

Verification on `22 - Taylor Swift.mp3`, using four seconds from 0:30 and a
+12 dB boost at 64 Hz, measured a sample peak of 0.53627545 with Automatic
Headroom and 0.99000001 with Limiter Only. The limiter engaged in the latter
case; neither run had an underrun. A Slowed FLAC from the same section retained
artist Taylor Swift, used the explicit title `22 (My Title Test)`, and reported
zero clipped samples.

Release build and all 27 CTest suites passed. Regressions cover extreme single-
and multi-band boosts, switching comparison modes during playback, sample-exact
EQ-off equivalence, preference persistence, and UTF-8 title metadata in all three
export formats. Manual checks confirmed the suggested Slowed title, independent
filename in the Music-folder destination picker, retained text after cancelling
that picker, close-save prompt transitions, and animated comparison selection.
The manual instance used isolated preferences and a copy of 22. The original
MP3's SHA-256 remained unchanged.
