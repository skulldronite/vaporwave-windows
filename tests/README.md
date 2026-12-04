# Maintained regression tests

## Completed quality migration

Quality migration completed locally on 2026-12-04: **0 first-party findings and 0 failed
automated checks** in final x64 Release-only cycle 6. No Debug or ARM64 build ran in this migration.

- MSVC optimized Release build and all 62 maintained cases / 12 CTest processes passed.
- All installed gates passed: basic hooks, per-language limits, Google clang-format, full
  136-source clang-tidy, CMake formatting/lint, native Cppcheck and LLVM Release/ThinLTO/tests.
- Installer integration passed 15 assertions. No new permanent test cases were added.
- Cppcheck processed exactly 136/136 expected sources, with no missing/unexpected paths or
  critical scanner errors; 186/189 checkers were active for this configuration.
- Its first-party finding count is 0. Separately retained: 2,247 dependency diagnostics, which
  are unreviewed reports rather than confirmed defects. No third_party files were changed.
- 673 informational system-header notices retain actual external file resolution and loaded
  std/windows model evidence. External SDK/STL implementation is modelled, not analysed by
  the native pass. Unresolved project headers, incomplete coverage and scanner failures fail.

Evidence: `%TEMP%/vaporwave-quality-gates-20261204/fix-cycle-6/results.json` and its logs.
Native evidence: `%TEMP%/vaporwave-cppcheck-58d4331177af42819644422ec41c4ee6/summary.json`,
`results.xml`, `dependency-report.json`, `progress.log`, compiler macros and model hashes.
Source hashes: `%TEMP%/vaporwave-quality-gates-20261204/cycle-6-verified-source-hashes.json`.

Implementation commit: `fa47a7019a206750b79e0e96d9771de99b76584f`.
Its normal installed hooks all passed, including full clang-tidy, native Cppcheck and LLVM
Release/ThinLTO/tests. Commit-time Cppcheck again covered 136/136 sources with 0 first-party
findings and 2,247 separately retained dependency diagnostics; third_party remains unchanged.
Evidence: `%TEMP%/vaporwave-quality-gates-20261204/commit-checkpoint/implementation-commit.log`
and `%TEMP%/vaporwave-cppcheck-d92e81e91dd54d0384bf7f7378edd555/summary.json`.
The six documentation files were restored and checked against backups after the hooks.
Post-hook source hashes are in `post-implementation-commit-source-hashes.json` under the
quality-gates evidence directory. Two new config files were normalized to checkout CRLF before
committing; no semantic source change followed the successful full audit.

This is the separate documentation checkpoint following that implementation commit; inspect
`git log -2` for both IDs. The owner authorized both local commits without attribution.
No staging split or historical patch restoration is needed. Keep normal installed hooks enabled.
Next release step: sign and verify fresh packages when the owner supplies the certificate.
No additional feature implementation is pending in the approved scope.
This first-party result does not claim zero dependency diagnostics or complete physical coverage.

## Earlier stable-upgrade record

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

## Latest stable-upgrade results

Historical stable-upgrade audit 3 (before this quality migration): **0 findings** in the completed software scope.

- Warning-free x64 Release and Debug builds, and ARM64 Release cross-build.
- All 62 maintained cases passed in each x64 CTest configuration; both combined modes also passed.
- Full 128-source clang-tidy analysis passed; formatting, limits and installed quality hooks passed.
- 132 external real-file decoder checks passed: Ogg/FLAC, four rates, repeated EOF, seek and reopen.
- 15 integrated installer assertions passed; original owned registry values were restored.
- x64 and ARM64 ZIP/payload hashes, eight license notices, PE architecture and private payload
  install/uninstall passed. ARM64 executable was not run. RequireSigned rejected unsigned output.
- Audit-reporting regression checks passed: native stderr / exit 37, next-stage continuation, missing command,
  all seven failed/blocked stages and early orchestration failure. Failure reports remain non-successful.
- Isolated visible GUI: 24 synthetic WAV tracks/covers, default 1280x800 and minimum 800x600,
  Slowed 0.85 / Normal 1.00 / Nightcore 1.25, track advancement and zero-underrun shutdown at 96 DPI.
  This GUI check preceded the decoder-only EOF correction; final component/tests cover that correction.

Evidence: %TEMP%/vaporwave-stable-updates-20261204. Primary logs: audit-3/results.json, audit-3.log,
release-combined-final.log, debug-combined-final.log, decoder-check-final.log,
audit-reporting-proof.log, final-all-hooks.log, final-package-proof.log and commit-*.log.
Audit 1 failed and its old summary omitted a native failure; it is not a pass. Audit 2 completed all seven
stages successfully before the reporting correction. The final audit 3 uses the corrected reporting.

The installer fixture suite uses private data, captures/restores its owned HKCU values and never launches
its text fixture executable. The real package proof separately installs/uninstalls actual payload files.
Current quality audit: `tools/Audit.ps1 -ReleaseOnly -IncludeIntegration`.
This runs MSVC Release/tests, every installed hook (including full clang-tidy, CMake checks,
Cppcheck and LLVM optimized Release/LTO/tests), then installer integration. It includes new files.
Debug and ARM64 builds are excluded by the owner's current instruction.
No permanent test cases were added in this migration; existing assertions were clarified.

## Remaining coverage

No ARM64 Windows PC or second monitor is available. ARM64 compilation passed; actual ARM64 execution
and physical cross-monitor transitions remain untested. Owner accepts code-reviewed assumptions for those
hardware areas. DPI/device injection tests are component evidence, not actual monitor/device transitions.
Full Narrator speech/focus, full OS contrast, touch/IME and physical device/sleep stress remain unexecuted.
The earlier Narrator check established keyboard coexistence only. Narrator was not activated in this upgrade
batch; no shortcuts, key bindings or startup entries were added.
Signing awaits the owner's certificate; no substitute was created. No upload/publication or push/pull occurred.
