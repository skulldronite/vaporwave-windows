# MP3 export duration correction

MP3 metadata and decoder length queries do not always match the number of PCM
frames returned by actual reads. The local 22 fixture reports 232.150204082
seconds in its tags, but the export decoder returns 10,234,415 frames at 44,100 Hz
(232.072902494 seconds). Previously, export requested the metadata-derived frame
count and treated the resulting clean end of stream as a read failure.

MP3 export now measures playable frames through the same decoder read and seek
path in a bounded-memory pass, then reopens the source for rendering. A selection
ending at the source endpoint uses that measured endpoint. Explicit earlier trim
boundaries remain sample-based, and out-of-range trim boundaries are rejected.
Decoder failures remain errors; no missing-duration tolerance or silence padding
is used. Cancellation is checked during measurement. This adds one streaming
decode pass for MP3 export, without retaining the decoded track in memory.

The generated MP3 regression fixture exercises overestimated and underestimated
metadata duration, exact normal/slowed/fast output sample counts, a saved FLAC
copy, valid trims, and rejection of a trim beyond playable audio.

A full processed export of the local 22 MP3 at 0.85 speed and 0.85 pitch produced
a readable FLAC containing 12,040,488 frames at 44,100 Hz (273.026938776 seconds).
The decoded output had nonzero signal energy, export completed at 100%, and the
source SHA-256 remained unchanged:
11DF4C43BC111760DF2CFD3F43F6894458EBF6E188DD2BBD72A6915AF27EE249.

The main FX Studio visualizer was not modified by this correction.

The final Release build passed all 25 CTest suites in 37.65 seconds, including
the new export regression. The packaged executable SHA-256 matches the Release
executable. The desktop Vaporwave-Windows-beta.zip was refreshed with this build.
