# Maintained regression tests

## Completed Debug and ARM64 verification

Follow-up verification completed locally on 2026-12-04: **0 first-party findings and
0 failed automated checks** across the full audit plus the additional ARM64 Debug build.
The owner explicitly authorized Debug and ARM64 verification after the earlier Release-only
migration. That earlier restriction is superseded for this verification batch.

- x64 Release and Debug builds passed, each with all 62 maintained cases / 12 CTest processes.
- ARM64 Release and Debug cross-builds passed, including application and test executables.
- All eight application/test PE headers match the intended x64 or ARM64 architecture.
- No compiler, linker or CMake warnings were found in the completed build logs.
- ARM64 executables were not run: no ARM64 hardware is available. Shared static-analysis gates
  use their existing x64 configuration; both ARM64 compiler configurations passed /W4 /WX.
- All 262 captured input files stayed unchanged during the complete audit/build cycle.

The following quality-gate details remain applicable to this completed follow-up:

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

Evidence: `%TEMP%/vaporwave-debug-arm64-20261204/cycle-1/results.json`,
`matrix-results.json`, `final-verification.json` and the per-stage build/test logs.
Native evidence: `%TEMP%/vaporwave-cppcheck-78a296db2cbb4e8bb0664b1455f84b98/summary.json`,
`results.xml`, `dependency-report.json`, `progress.log`, compiler macros and model hashes.
Pre-cycle input hashes: `%TEMP%/vaporwave-debug-arm64-20261204/pre-cycle-hashes.json`.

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

The initial quality documentation checkpoint is `137e6ca`; this follow-up records the later
Debug/ARM64 verification without source changes. Local commits contain no attribution.
No staging split or historical patch restoration is needed. Keep normal installed hooks enabled.
Next release step: sign and verify fresh packages when the owner supplies the certificate.
No additional feature implementation is pending in the approved scope.
This first-party result does not claim zero dependency diagnostics or complete physical coverage.

## Earlier stable-upgrade record

Current suite: 131 named cases in 23 CTest processes (86 core cases, 45 UI cases).
Latest full Release run: 131 cases / 0 failures, 23/23 processes, 25.10 seconds.
White-card/Storage/field-stability/deep-accent batch: Release build passed /W4 /WX; all35 UI
cases and8 core.accent cases passed in6/6 CTest processes (17.08 seconds). Native checks
confirmed focused/resting text, paste/selection, scrolling, history focus and sorting blur.
The glyph regression exposed WM_PRINTCLIENT losing resting text when its host was hidden;
the fully transparent host now stays initialized while its field is visible. No opaque overlay.
Hex/field/card/EQ Release build passed /W4 /WX. All33 UI cases and8 core.accent cases passed
in6/6 processes (17.10 seconds). Native isolated checks confirmed full-RGB input, slider reset,
focused hex scrolling, search alignment and balanced EQ rails. Only the field test's picker
target changed after those native checks; production source remained unchanged.
The full suite was not rerun for the compact shuffle / Storage caption refinement.
Previous full CTest: 103/104 cases passed, 17/18 processes (21.86 seconds).
All 24 then-existing UI cases passed. The existing audio seek-target case failed in two full runs but passed
three isolated audio-engine reruns; this intermittent failure remains unresolved.
Prior complete passing baseline: 104 cases / 0 failures, 18/18 processes (22.39 seconds).
Current lint/QC gates remain paused; the earlier audit record above is historical.
Tests link the production VaporwaveCore and VaporwaveUi; there is no test-framework download.
Assertions remain active in Release. BUILD_TESTING defaults to ON.
Historical original-test proposals/evidence are preserved in ../docs/history/20261204-tests-README.md.
The owner explicitly approved this maintained expansion after the original 33-case batch.

## Running

For the current continuation, build only with
`powershell -ExecutionPolicy Bypass -File build.ps1` (Release).
The Debug/ARM64 authorization recorded above applied to the earlier verification batch.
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
| queue | 8 | Occurrences, edit/current mapping, repeat/shuffle, near-end shuffle and mixed order. |
| userdata | 9 | Settings/collections, failure recovery, playlists, history/recents, stats, artwork and first-launch defaults/persistence. |
| library | 5 | IDs/search keys, snapshots, grouping, compilation artists and spotlight ordering. |
| text-lyrics | 6 | Unicode, sorting/format/hash, genre and timed/plain lyric parsing. |
| tags | 10 | WAV/ID3/Vorbis metadata, malformed/bounded data and extension policy. |
| audio-primitives | 4 | Ring wrap/SPSC concurrency, equaliser response and spectrum bounds. |
| audio-engine | 6 | Stereo decode/seek/EOF, headless transport, failure/clear/reinit, latest loads, finite FX and the seek target held until the engine applies it. |
| scanning | 4 | Overlap/change/rename/delete, latest rescan/cancel and malformed/versioned cache recovery. |
| controller | 4 | Long missing prefix, bounded failed-repeat recovery, occurrences/mute and listening clock. |
| containers | 4 | FLAC/Ogg truncation, MP4 nested bounds and reused metadata output. |
| codecs | 2 | Generated valid FLAC lossless decode and actual Windows AAC encode/decode/seek/reopen. |
| covers | 9 | Shared embedded/external/playlist persistence and invalidation, legacy cached-pixel accent refresh, same-run disk-budget trimming, JPEG shrink, bad covers and request deduplication. |
| accent | 9 | Dominant and small-detail colours, weak-hue recovery, isolated noise rejection, neutral metadata, theme fallback, softened saturation and readable light/dark fill/ink roles. |
| tempo | 1 | Slowed/Nightcore quick buttons need both speed and pitch. |
| spectrum-detail | 5 | Bounded broad peak bands at six sample rates; brief and sustained bass/mid/treble response and silence release; decoded playback spectrum; disjoint direct FFT ranges, raw tone amplitude and immediate silence. |
| player-controls | 7 | Glow DPI/transform invariance and state restoration; tempo sync/Normal; travelling shuffle-highlight/repeat frames; nine-destination outgoing/rising/settled entrance and input boundaries; compact menu order/placement, label-only layout, plain hover, chevron reset and rendered Normal/active shape transitions; repeated tempo chevron/body/outside cursor transitions at both player heights. |
| ui | 9 | Responsive focus, accessibility, DPI/recovery, lyrics/contrast, SMTC, 10k navigation, hex colour field, Licenses page, overlay/scroll. |
| appearance | 6 | Default artwork/light-dark rendering, per-frame reveal layout, six scrolling headers/virtualization, recovered FX height, responsive FX headers/equal-height cards/visualizer growth and preset/slider stability, custom-preset access, short-window scrolling and favourite removal/cancellation/focus/empty transition. |
| fields | 6 | Full-range hex storage/contrast, invalid input, hue-default reset, focused scrolling/clipping, stable focused/resting glyph pixels, focus-outline progression/reversal/continuity, white card faces with themed accents, and animated search sorting. |
| fx-motion | 5 | Animated local/player-driven sliders and resets, editing/saving/restoring shared tempo presets, expanded visualizer geometry/navigation preference and adaptive bar count; independent temporary preview/expanded sidebar tuning values/export/reset/visibility, eight response choices, supplied defaults, direct density ratios and optional response times. |
| lyric-motion | 2 | Neutral white active lyrics, intermediate size/colour/hover frames, stable wrapped row metrics and seeking, queue/synced/plain transitions and rapid reversal. |
| storage-pages | 7 | Unlimited/limited disk cache, category accounting/selective clear/shared/global protection, memory-key aliases and replacement decodes, stale completions, balanced Settings/centered preview, three paginated spotlights with preserved sort batches and intermediate scroll offsets, six sticky toolbars with36px Play all, sorting/discs and single-fire animated card shuffle. |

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
Current quality audit: `tools/Audit.ps1 -IncludeArm64 -IncludeIntegration`.
The follow-up also ran `build.ps1 -Config Debug -Architecture arm64` after the audit.
This runs MSVC Release and Debug builds/tests, every installed hook (including full clang-tidy, CMake checks,
Cppcheck and LLVM optimized Release/LTO/tests), installer integration and ARM64 Release cross-build. It includes new files.
The owner authorized both Debug and ARM64 verification; ARM64 runtime remains unavailable.
No permanent test cases were added in this migration; existing assertions were clarified.

## Remaining coverage

No ARM64 Windows PC or second monitor is available. ARM64 compilation passed; actual ARM64 execution
and physical cross-monitor transitions remain untested. Owner accepts code-reviewed assumptions for those
hardware areas. DPI/device injection tests are component evidence, not actual monitor/device transitions.
Full Narrator speech/focus, full OS contrast, touch/IME and physical device/sleep stress remain unexecuted.
The earlier Narrator check established keyboard coexistence only. Narrator was not activated in this upgrade
batch; no shortcuts, key bindings or startup entries were added.
Signing awaits the owner's certificate; no substitute was created. No upload/publication or push/pull occurred.

Sidebar contrast batch: Release passed /W4 /WX; all35 UI and9 core.accent cases passed in6 CTest processes (17.44s). Navigation contrast covers1152 accent/theme combinations and system high-contrast. Full suite not rerun.

Stronger sidebar/selected-option/richer-accent batch: Release /W4 /WX passed;35 UI+9core.accent cases passed in6CTest processes (18.91s). Existing contrast case now checks7:1 sidebar ink,4.5:1 selected chips across hover/press, richer factory saturation and white controls. Full suite not rerun.

Moderated factory saturation: Release /W4 /WX passed;35UI+9core.accent cases passed in6CTest processes (17.12s). Fullsuite not rerun.

Further saturation moderation: Release /W4 /WX passed;35UI+9core.accent cases passed in6CTest processes (17.64s). Fullsuite not rerun.

Saturation boost +10%: Release /W4 /WX passed;35UI+9core.accent cases passed in6CTest processes (17.27s). Fullsuite not rerun.

Total displayed accent saturation -10%: Release /W4 /WX passed;35UI+9core.accent cases passed in6CTest processes (17.86s). Checks include softened fill saturation across12hues and unchanged contrast requirements. Fullsuite not rerun.

White shuffle card restoration: Release /W4 /WX passed;6 ui.fields cases passed (2.56s). Native Tracks screenshot verified white faces with themed details. Fullsuite not rerun for this colour-only change.

Temporary spectrum-response comparison: 3 signal cases cover strong onsets, sustained-note
fluctuation control, separated bass/mid peaks, pause release and 30/60/144 fps. Final full
run passed 128 cases; initial known intermittent audio seek assertion passed on unchanged rerun.

Four-mode native visualizer replacement (2026-12-14): Release /W4 /WX passed in one build.
131 cases / 0 failures across 23 processes, 24.88s on unchanged full rerun after the known
intermittent seek-target assertion. Original 24-band output remains unchanged. Signal cases
cover measured 64/per-bar ranges, rate/count boundaries, three independent tones, decoded
playback, pause and Eleven capture cadence/quantization/normalization. Three response cases
now cover Eleven factory128ms animation, per-capture retargeting, zero extra shaping,
optional temporal/variation controls and frame rates. UI cases cover four choices, separate
mode/view defaults and reset/export, fixed32 Eleven bars versus adaptive counts. Native muted
review verified both menus/defaults and preview independence. Listening verdict remains open.
Eleven behaviour is independently implemented C++; no external source was copied. Native
floatFFT/device capture cannot promise bit-identical Android fixed-point results.

Five isolated visualizer profiles (2026-12-14): Current plus Linear, Shape-preserving cubic,
Reduced overlap24/1024FFT and Moderate detail32/2048FFT replace the rejected comparisons.
Release /W4 /WX passed after a corrective rebuild for duplicate first FFT edges at44.1/48kHz.
Final full suite131cases/0failures,23processes,25.05s. Existing signal cases now verify unique
ranges, independent tone peaks, original24 unchanged, window timing/freshness/pause/playback.
Three response cases cover original/linear slopes, cubic anchor/monotonic/no-overshoot checks
across80 irregular shapes, temporal response/frame rates and normalized viewport heights.
UI cases cover five choices, all four values/reset/export independent by profile/view, and
adaptive density across preview/expanded/narrow/wide layouts. Native normal-profile review
confirmed defaults/isolation and restored observed100%/1.20/80ms/110ms to each expanded bank;
preview/factory defaults remain100%/1.50/30ms/110ms. Listening verdict remains for the owner.

Height tuner range (2026-12-14): 20..200%, factory100% unchanged. Standard Release passed;
focused ui.fx-motion/ui.spectrum-response:8cases/0failures,2processes,1.15s. Updated slider
mapping and independent endpoint/reset/export coverage; response checks125/150/175/200%
scaling without temporal-envelope changes. Full suite not rerun (previous baseline131).
Native review verified200%, restoredModerate detail in both views: expanded100/1.70/60/110,
preview100/1.35/30/110, independently. Drawing clip keeps amplified bars within the viewport.

Visualizer density/overlap/analysis controls (2026-12-14): final Release /W4 /WX passed;
132cases/0failures across23processes,27.81s. One compile correction and one test-fixture
correction required (2s fixture was shorter than2261ms playback; extended to4s).
Current/Linear/Shape-preserving cubic/Reduced overlap/Moderate detail retained; Moderate
overlap added with original floor/ceil frequency edges. Direct DFT oracle checks its default
32/2048 output. Configuration checks cover six rates,12/24/32/40/128/256 measurements and
1024/2048/4096/8192 FFTs, unique-bin safety for disjoint profiles, stale-frame rejection,
window timing, reset/zero-fill/default compatibility and custom256/8192 decoded playback.
UI cases verify six profiles, independent view/profile controls/reset/export,25..200% density,
unchanged default density, and independent expanded/preview tuner toggles. Native review
confirmed limits, density reduction, resets and toggles. Final session restoration is recorded
in context section90; temporary banks reset on exit. No owner listening-quality verdict yet.


## Production visualizer (2026-12-14)

The experimental profiles above are retired. Active coverage now checks Resonance (fixed
256-range Network analysis) against the archived native oracle across six sample rates,
and Alternative's original 24-range eased response. Bar calibration is internally0.83;
preview and expanded presentations share one preview-derived count for each profile.
Tests cover intermediate expand/collapse geometry and continuously interpolated view settings,
independent profile/view banks, keyboard increments, confirmed factory reset, dynamically
checked reset visibility, and previous-session snapshots remaining frozen during autosave.
User-data round trips retain both active and inactive profiles and advance the snapshot only
when closing an edited session. Malformed snapshots stay unavailable; numeric bounds clamp.
Initial full run:22/23CTest suites passed; shared-count test now paints the updated Expand
button label before invoking it again, matching a visible frame. Final verification pending.

Final verification: Release built;131 cases/0 failures,23/23CTest processes,27.50s.
Native isolated GPU UI/persistence checks passed; details in context.txt section95.

## Interface polish and licensing (2026-12-14)

Final standard Release build passed; 134 cases, zero failures, 23/23 CTest processes,
27.08 seconds. Logs are in build/scratchpad/interface-polish-20261214, with final suffix
build-resize-verified.log and tests-resize-verified.log.
Added regression coverage for three-entry history migration/eviction/promotion, opaque
clipped history opening/closing/reversal, saved gradient preference, monochrome visualizer
geometry, live Queue title colours without rebinding, exact active/inactive tempo tooltips,
information/license controls, and first-frame growing/shrinking window layout dimensions.
Native isolated GPU checks confirmed final maximize/restore layout, tuner chevron/menu,
gradient persistence, recent selection and embedded BSD credit/clauses/version.
