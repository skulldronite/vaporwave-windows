# Vaporwave for Windows

Vaporwave is a native Windows music player.

## Track editor

Open Track Information from a track's menu or the Now Playing information button,
then select the pencil beside Close. The editor saves changed tags directly into
MP3, FLAC, M4A and standard RIFF WAV files. MP3, FLAC and M4A also support cropped
cover artwork. WAV editing supports title, artist, album, genre, date and track number.
The metadata editor does not change audio encoding.

Saving prepares and verifies a separate file before replacing the original.
Playback briefly releases the file if the current track is being edited.
Locked, read-only, externally changed or unsupported files produce an error.

The stable TagLib 2.3.2 dependency is used under MPL 1.1. Its unchanged release
source archive and license notices accompany the application in `licenses`.
Keep that directory with redistributed builds. UTF8-CPP 4.2.0, included in the
TagLib release, retains its Boost Software License notice there.

## Export Audio

Open Track Information and select Export Audio beside the pencil. Preview the
original or processed track, choose a saved playback preset or custom speed and
pitch, and optionally trim with a zoomable time ruler, waveform handles and
start/end timestamps. The wider editor does not scroll. Preview uses
its own playback state and pauses the main player without changing its presets.

Save New Copy offers MP3 for FLAC/WAV sources, or FLAC for other supported sources.
Keeping the original format is available for WAV, FLAC and MP3. Source sample
rate and PCM bit depth are retained when keeping WAV/FLAC; MP3 uses the source
bitrate when known. Unsaved edits are confirmed before closing. The source and existing
destination files are never overwritten. Export runs in the background and can
be cancelled. AAC, ALAC and M4A inputs are excluded from this feature; metadata
editing remains available for supported files.

MP3 uses stable LAME 3.100 as a replaceable `mp3lame.dll`; FLAC encoding uses
stable libFLAC 1.5.0. Keep the DLL and `licenses` directory with the application.
That directory includes LAME's LGPL text, corresponding source archive and
standalone rebuild instructions, plus libFLAC's BSD notices and source archive.
Vaporwave's original code remains BSD 3-Clause.

## License

Copyright (c) 2026 Vishan Karunaratne (skulldronite).

All original files in this repository are licensed under the
[BSD 3-Clause License](LICENSE). That covers the source code, build scripts, tests,
documentation, the Vaporwave icons and other artwork made for the project, and every
file added in future versions, unless a file or folder states otherwise. Commercial use,
modification and redistribution, including use in closed-source software, are permitted
subject to the license conditions. Redistributed source must retain the
copyright notice, conditions and disclaimer. Binary distributions must reproduce them in
their documentation or other accompanying materials. The author's and contributors' names
cannot be used to endorse derived products without prior written permission.

Third-party libraries, fonts and icon assets retain their own licenses and notices.
Their full notices and Vaporwave's license are available in Settings > Licenses.
See also the notices under `assets/licenses` and the applicable `third_party` directories.
A new third-party component needs its notice added there before it ships; see
[CONTRIBUTING.md](CONTRIBUTING.md).
