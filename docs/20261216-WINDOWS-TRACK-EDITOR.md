# Windows track editor

Implemented from scratch in native C++. No Android source was copied or modified.

## Entry and editing

The shared Track Information popup has a pencil immediately left of Close. Both
the Now Playing information button and track menus reach that popup. Unsupported
file formats show a disabled pencil with an explanatory tooltip.

The editor reads actual file tags asynchronously. Missing title tags stay empty,
rather than substituting the filename used by the library display. Only fields
changed by the user are submitted. Blank changed values explicitly clear tags.
Track and disc positions retain existing totals when their numbers are changed.
Recording dates accept YYYY, YYYY-MM and YYYY-MM-DD, with calendar validation.

MP3, FLAC and M4A/MP4 support all eight text fields and front-cover replacement.
Standard RIFF WAV supports title, artist, album, genre, date and track number.
Technical audio information is read-only. The existing Windows image cropper
accepts a replacement image, allows positioning and zoom, and creates a 512px PNG.
Other embedded pictures are retained when replacing a front cover.

Dirty drafts require confirmation before discarding. Escape in that confirmation
keeps the editor and draft. Reading and saving disable editing as appropriate.
The content scrolls independently of the fixed header and action area, with a
stacked artwork layout for narrow windows. Existing popup animation is retained.

## Save transaction

1. Validate the draft and compare the source's size, write time and file identity
   with its initial snapshot. Reject file links and read-only sources.
2. Hold a read handle that denies writes and deletion. Copy to a unique file in
   the same directory; the original is not opened for writing.
3. Apply changed fields through TagLib and reopen the copy to verify properties
   and embedded artwork. Keep unrelated properties and images.
4. Independently compare streamed SHA-256 hashes and lengths of audio payloads.
   Container parsing supports MP3, FLAC, standard WAV and nonfragmented MP4.
   Unverifiable layouts are rejected rather than saved optimistically.
5. Flush the verified copy. If this is the currently playing track, capture its
   position and playback state, clear the decoder and wait for handle release.
6. Check the source identity again and use Windows ReplaceFile with a backup.
   Replacement errors preserve any recovery backup and report its path.
7. Reload playback at its captured position, refresh library metadata, lyrics,
   artwork and system media information, then return to updated Track Information.

Canceling preparation removes its temporary copy. This is a single-track editor;
it does not rename audio files or apply album-wide edits. MP4 fragmentation and
nonstandard/RF64 WAV are deliberately rejected by the audio verifier.

## Dependency and redistribution

TagLib 2.3.2 is a stable upstream source release, kept unchanged in third_party.
Source: https://taglib.org/releases/taglib-2.3.2.tar.gz

SHA-256: 3ca2d8afaa7f1cf7f6ed10e511ebc368bfacd6dcaa3dbfa690b89e502e8963dc

Vaporwave uses its MPL 1.1 license option. The unchanged source archive and full
notices, including the bundled UTF8-CPP 4.2.0 Boost license, are copied to the
application's licenses directory. Settings > Licenses includes the notice.
Keep the licenses directory with binary redistributions. Original Vaporwave
source remains BSD 3-Clause.

## Verification

The maintained track-editor suite covers format round trips, Unicode, field
clearing, artwork replacement and preservation, cancellation, external changes,
locked/read-only files, malformed input and validation. The fields UI suite covers
the pencil entry point, direct tag values, validation, discard/keep behavior and
asynchronous save returning to refreshed details. All fixtures are isolated copies.

Final optimized x64 Release build passed with warnings treated as errors. All 24
CTest suites passed in 28.01 seconds. Initial cache-worker deadline failures under
concurrent optimized linking did not recur when the final build was idle.

Live Windows verification used a copied MP3 and scratch preferences. Checked the
information pencil, text entry, dirty Save state, artwork picker, crop zoom and
drag, artwork preview, saving the current paused track, updated Now Playing and
track details, reopening saved title/artwork, and scrolling to the lower fields.
The isolated test instance was closed after verification. User audio files were
not edited. The final build also uses the normal themed missing-art note.

Packaging now includes Vaporwave's own license and TagLib's release source/notice.
Fixed an existing packaging reference to missing RELEASE.md by using README.md
when that optional release document is absent. The resulting package's manifest
hashes and final executable were verified. All 572 vendored upstream source files
were compared with the pinned archive and remain unchanged.

Evidence: build/track-editor-final-build.log, build/track-editor-final-tests.log,
build/track-editor-package.log and build/scratchpad/track-editor-20261216/package.
