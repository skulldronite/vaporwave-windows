# Maintained regression tests

Current suite: 62 named cases in 12 CTest processes (55 core cases, 7 UI cases).
Tests link the production VaporwaveCore and VaporwaveUi; there is no test-framework download.
Assertions remain active in Release. BUILD_TESTING defaults to ON.
Historical original-test proposals/evidence are preserved in ../docs/history/20261204-tests-README.md.
The owner explicitly approved this maintained expansion after the original 33-case batch.

## Running

Build using build.ps1 (Release), or build.ps1 -Config Debug.
Then run:

```powershell
ctest --test-dir build/release --output-on-failure
ctest --test-dir build/release --output-on-failure -L core
build/release/VaporwaveTests.exe all
build/release/VaporwaveTests.exe controller
```

Each core suite has a 30-second timeout; UI has 90 seconds and runs serially.
Do not run a visible Vaporwave session concurrently with SMTC UI tests: media registrations can conflict.
The test runner accepts one suite name or all; unknown/empty selections fail.

| Suite | Cases | Coverage |
|---|---:|---|
| queue | 7 | Occurrences, edit/current mapping, repeat/shuffle and mixed order. |
| userdata | 8 | Settings/collections, failure recovery, playlists, history/recents, stats and artwork. |
| library | 5 | IDs/search keys, snapshots, grouping, compilation artists and spotlight ordering. |
| text-lyrics | 6 | Unicode, sorting/format/hash, genre and timed/plain lyric parsing. |
| tags | 7 | WAV/ID3/Vorbis metadata, malformed/bounded data and extension policy. |
| audio-primitives | 4 | Ring wrap/SPSC concurrency, equaliser response and spectrum bounds. |
| audio-engine | 5 | Stereo decode/seek/EOF, headless transport, failure/clear/reinit, latest loads and finite FX. |
| scanning | 3 | Overlap/change/rename/delete, latest rescan/cancel and malformed/versioned cache recovery. |
| controller | 4 | Long missing prefix, bounded failed-repeat recovery, occurrences/mute and listening clock. |
| containers | 4 | FLAC/Ogg truncation, MP4 nested bounds and reused metadata output. |
| codecs | 2 | Generated valid FLAC lossless decode and actual Windows AAC encode/decode/seek/reopen. |
| ui | 7 | Responsive focus, accessibility, DPI/recovery, lyrics/contrast, SMTC, 10k navigation, overlay/scroll. |

## Isolation and what the checks establish

Each test process creates a fresh GUID-named TEMP directory before AppDataDir is first used, replaces
VAPORWAVE_DATA_DIR, sets VW_NOREG=1 and checks cleanup. Data and generated media stay outside the repo.
Core audio is headless and never opens an output device. UI creates owned hidden software-rendered windows.
FLAC/WAV fixtures are generated locally; the AAC fixture uses the installed Windows encoder, not a download.
UI tests use production controls, COM providers, Direct2D/DirectWrite and SMTC on the private test window.

The listening-clock regression uses delivered output frames: UI stalls/sleep/loading cannot earn play credit.
Its output requirement is six seconds within a five-second headless deadline; the loop waits only for decoder
refill. Sleeping after every simulated block was incorrect because Windows timer granularity affects elapsed time.

DPI checks render at 96/120/144/192 and inject the app's WM_DPICHANGED handling. They do not establish actual
OS scale changes or real monitor transitions. High-contrast palette checks do not establish a full Narrator or
OS contrast session. Graphics recovery is forced through the production recovery method, not physical GPU loss.
Navigation timing covers cold/warm production construction/layout with 10,000 synthetic tracks and a stall bound;
it is not a complete GPU frame-rate or long-duration memory benchmark.

## Latest results

Audit 4 (2026-12-04): warning-free Release and Debug builds; all 62 cases passed in both CTest configurations
and both all-suites runs. Full 128-source analysis passed with zero findings. Earlier failed runs are retained
externally and are not passes. EOL-only normalization afterward preserved canonical C++ content.
Evidence: %TEMP%/vaporwave-expanded-work-20261204/audit-4 and audit-4-*-all.log.

The separate tools/release/Test-Installation.ps1 suite passed 15 assertions with -IncludeIntegration.
It uses a private payload/installation, captures and restores its exact owned HKCU values, preserves extra files,
rejects tampering/traversal/changed payloads and does not alter Windows default-app choices.
Without integration it tests filesystem behaviour only. Its fixture executable is text and is never launched.

Full audit entry point: tools/Audit.ps1 -IncludeIntegration (after implementation and restored normal gates).
Final all-file installed hooks passed, including full analysis. Package archive/payload hashes,
required notices, x64 identity and actual isolated install/uninstall passed. Normal hooks also passed
for 608cc7e (core), 8dfdef3 (UI/tests) and abbef3f (release). Exact logs are under the evidence root.

## Remaining coverage

The owner has accepted code-review assumptions for unavailable ARM64/cross-monitor hardware.
A Narrator keyboard coexistence smoke check passed Tab/Albums activation after the owner cleared startup;
spoken announcements and full screen-reader focus behaviour were not validated from available captures.
Actual ARM64 build/runtime, physical monitor changes, full Narrator speech/system contrast, touch/IME and forced
output-device/sleep transitions have not passed hardware tests. Signing waits for a later certificate.
Further malformed-media fuzzing, artwork race/eviction stress and prolonged performance are opportunities,
not evidence supplied by these 62 cases. Never turn an unexecuted check into a zero-finding pass.
