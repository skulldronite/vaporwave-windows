# Vaporwave for Windows

Vaporwave is a native Windows music player.

## Track editor

Open Track Information from a track's menu or the Now Playing information button,
then select the pencil beside Close. The editor saves changed tags directly into
MP3, FLAC, M4A and standard RIFF WAV files. MP3, FLAC and M4A also support cropped
cover artwork. WAV editing supports title, artist, album, genre, date and track number.
Audio encoding is read-only.

Saving prepares and verifies a separate file before replacing the original.
Playback briefly releases the file if the current track is being edited.
Locked, read-only, externally changed or unsupported files produce an error.

The stable TagLib 2.3.2 dependency is used under MPL 1.1. Its unchanged release
source archive and license notices accompany the application in `licenses`.
Keep that directory with redistributed builds. UTF8-CPP 4.2.0, included in the
TagLib release, retains its Boost Software License notice there.

## License

Copyright (c) 2026 Vishan Karunaratne (skulldronite).

Vaporwave's original source code is licensed under the [BSD 3-Clause License](LICENSE).
Commercial use, modification and redistribution, including use in closed-source software,
are permitted subject to the license conditions. Redistributed source must retain the
copyright notice, conditions and disclaimer. Binary distributions must reproduce them in
their documentation or other accompanying materials. The author's and contributors' names
cannot be used to endorse derived products without prior written permission.

Third-party libraries, fonts and icon assets retain their own licenses and notices.
Their full notices and Vaporwave's license are available in Settings > Licenses.
See also the notices under `assets/licenses` and the applicable `third_party` directories.
