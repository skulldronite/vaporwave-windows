# Core regression tests

## Completed artist-section source commits (2026-12-02; current)

The owner resumed and explicitly authorized all three logical commits. Both source commits are complete:
- 88ff444dcd7e9379065cb8d3147c095aa39df436: Fix singular song count on artist cards (PagesGroups.cpp only).
- b89a3ce655fe701419a9eab2001d5e1b037a812a: Add album sections to artist detail pages (the other seven sources,
  including the ordinary/nested A-Z offset correction). This approved documentation checkpoint follows them.
Every applicable installed commit hook passed: focused caption analysis and full 109-source feature analysis,
formatting, limits and preliminary checks. No hooks were bypassed. Normal pre-commit temporary isolation restored
all thirteen source/document files unchanged, confirmed against the compaction SHA-256 manifest after each commit.
No historical patch needs restoring. No implementation changes were needed while committing.
Logs: %TEMP%/vaporwave-artist-albums-caption-commit-20261202.log and
vaporwave-artist-albums-feature-commit-20261202.log; this documentation commit uses
vaporwave-artist-albums-doc-commit-20261202.log. Source hashes still match the verified checkpoint.
Earlier completed verification remains valid: warning-free final Release build, five core suites / 33 cases,
182 temporary component assertions and isolated GUI at minimum/default/maximized sizes at 96 DPI. Those checks
were not repeated unnecessarily. Other DPI/cross-monitor, touch/Narrator/IME and documented race/rescan limits
remain untested. Exact evidence and implementation details are preserved in the historical checkpoint below.

Next proposal, REVIEW ONLY: add six genre-detail sorts (Title, Artist, Album, Date added, Length, Year) and a
labelled direction capsule. Current detail code fixes genres to Title ascending; matching WinUI detail/widget
code and both sorting helpers were read fully. Existing SortedTracks comparison/tie rules match the reference.
Keep selection/direction local to each cached detail page, retained through Back and library refresh, with
row/header Play using the displayed order and Shuffle using the same genre membership. Sorting must not start
playback. Retain missing/recovery focus cleanup, song menus and artwork callback cancellation.
Reuse/extract existing search sort rendering into a small shared helper, preserving search behaviour; measure
and wrap genre header actions at 800 x 600 so Play/Shuffle/sort/direction all fit without changing default/minimum
window size. Verify six sorts/both directions/ties, queue identity, refresh/recovery and search regression using
applicable build/hooks, existing core cases, temporary assertions and isolated GUI. No new permanent tests.
This is a proposal: WAIT for implementation/verification approval. No genre source changes have started.
Playlist header/artwork and spotlights remain later. Commit approval is consumed by these three logical commits.
Keep scratch outside the project, never modify third_party, push/pull or add attribution. Beep when complete or
needing help, and proactively recommend next steps. The older pause instructions below are historical.

## Historical verification before artist commits (2026-12-02)

Warning-free final Release build, full 109-source analysis and focused TrackList follow-up passed.
Existing five core suites / 33 cases passed (1.45 seconds); unchanged core was not retested unnecessarily.
Temporary final Release-object checker passed 182 assertions, exit 0, empty stderr; no permanent tests added.
Coverage includes compilation membership, stable card Open/Play, album-wide versus artist-only queues, captions,
refresh/recovery/focus, bounded virtualization, three layout widths and direct/nested A-Z scroll offsets.
The old artist-grid singular caption and an initial ordinary-list A-Z offset regression were corrected at cause.
Final evidence: %TEMP%/vaporwave-artist-albums-component-20261202/final-results.log. Failed/stalled launcher
attempts are documented in HANDOFF.md; successful final compile/link used unchanged production flags and tools.
Isolated GUI at 96 DPI passed default/minimum/maximized layout, Tab/Enter Open/Back, row Play/More placement
and singular caption. Standalone final GUI registered media controls and closed with zero underruns.
No alternate DPI, cross-monitor, touch/Narrator/IME, forced artwork race or fresh GUI rescan claim.
Full details/limitations and saved snapshots are in HANDOFF.md/pause.txt. Owner approved the three logical
commits, explicitly deferred until after compaction; do not commit or repeat checks during this pause.
Implementation verification is complete. Normal commit hooks remain required after resume.
Latest approval/document snapshots: %TEMP%/vaporwave-artist-albums-compaction-checkpoint-20261202.
Further permanent artist-section tests remain proposals only; the 182 checks are external temporary coverage.

Album-detail feature commit 3332bd6 passed all installed hooks, including full 107-source analysis.
This approved documentation checkpoint follows it. Album-detail batch (2026-12-02): warning-free final Release
build; existing five core suites / 33 cases passed in 0.24 seconds. Full 107-source analysis completed with
one capture finding, corrected at its cause; all installed hooks/focused analysis for corrected sources passed.
Temporary checks against final Release objects passed 220 assertions, including the exact minimum content
width and a long artist caption. Isolated GUI at 96 DPI passed at 1280 x 800, 800 x 600 and maximized 1600 x 860, including disc
boundaries, numbers, correct disc-2 playback, More menus, artist navigation by click and keyboard, and single-disc
heading omission. HANDOFF.md records exact evidence, initial corrected findings and limits. No permanent tests.
Further permanent-test proposal only: disc/display-row mapping, per-disc number fallback and header geometry
could receive focused regression coverage later; none is authorized or added in this batch.

Count-sort source commit c309626 passed all applicable installed commit hooks, including focused
PagesGroups.cpp analysis. This documentation checkpoint follows the verified feature.

Count-sort batch (2026-12-02): warning-free Release build, applicable hooks/focused analysis and existing
five core suites / 33 cases passed (0.27 seconds). Temporary component assertions against Release objects
passed 118 checks: explicit unequal counts/ties, direction/visibility/focus, sorted Play identity, changed
snapshots and empty/recovery. Isolated GUI passed at 96 DPI, including 800 x 600. Run app-entry-point component
checks and GUI sequentially: overlapping registrations caused a Windows media-control conflict in the first
GUI session; final standalone recheck registered successfully and closed cleanly. HANDOFF.md records evidence
and limits. No new permanent tests were added; broader test areas remain proposals.

Library-card source commits: ab8976e (hover correction), 1f47128 (menus/Play). Both passed all
applicable installed commit hooks, including full 106-source analysis for the latter.

Library-card batch (2026-12-02): final warning-free Release build passed; five core suites / 33 cases
passed (0.42 seconds). Full 106-source analysis plus focused cause corrections passed applicable checks.
Temporary component checks against final Release objects passed 180 assertions: group queue order/insertion,
Shuffle membership, disc ordering, menu identities across snapshot changes/removal/recovery, sorting, pooling,
keyboard and focus. Final checker compile/link used production warnings-as-errors; stderr is empty, exit 0.
Isolated GUI checks at 96 DPI passed, including 800 x 600, recycled hover correction and a 72-track rescan.
HANDOFF.md records evidence, corrected external fixture mistakes and limits. These are temporary component
checks, not additional permanent tests or complete UI/platform coverage. No new permanent tests were added.

Completed empty/not-found commits (2026-12-02): cd09fe5 saves the six-file behaviour change; a449baf separately
saves the responsive detail header. Both passed every applicable installed commit hook, including full
104-source analysis for the first and focused detail analysis for the second. Final source hashes match the
verified external snapshots. This approved documentation checkpoint follows them. The earlier interrupted
commit scan and staging split are historical; do not restore old patches or repeat completed tests.

Empty/not-found batch (2026-12-02): existing five suites / 33 cases passed in 0.28 seconds. No subsequent core
changes and no new permanent tests. Final warning-free Release build and applicable source hooks passed,
including the full 104-source analysis and focused corrections. Temporary external component checks against
final Release objects passed 65 assertions (transitions, missing keys, playlists, focus, geometry, scanning and
search); these are not permanent core cases. Isolated GUI checks passed at 96 DPI, including the corrected
800 x 600 detail header, native import actions, wrapped messages and last-favourite countdown. HANDOFF.md
records exact evidence and limits. Further test opportunities below remain scan-only proposals.

Verified on 2026-12-01: Release build without warnings/errors; five CTest suites / 33 cases passed in 0.80 seconds.
Full first-party static analysis plus focused corrections/rechecks passed; no checks were disabled. The direct
all-suites mode passed, and an unknown suite returned failure as intended. This is the first batch, not complete
core or application coverage.

`VaporwaveTests` links the real `VaporwaveCore`. It needs no test-framework download, visible app, audio device,
music collection or registry registration. Checks remain active in Release builds. CMake's standard
`BUILD_TESTING` option defaults to ON. The test target uses the same compiler warnings, security options and
static analysis as the other first-party targets.

After an approved build:

```powershell
ctest --test-dir build/release --output-on-failure -L core
```

CTest registers five independent test processes, each with a 30-second timeout. The executable can also run a
single suite (`VaporwaveTests.exe queue`) or all suites (`VaporwaveTests.exe all`). An unknown suite fails rather
than reporting a successful run of zero tests. Each case prints its name; failures include the source location.

Each process creates a unique `vaporwave-core-{GUID}` directory under the Windows temporary directory. Before
calling any core code that obtains the data path, it overrides `VAPORWAVE_DATA_DIR`, sets `VW_NOREG=1` and sends
logs to stdout. An inherited data-directory override is replaced. Synthetic files are generated at runtime;
no media fixtures or generated state live in the repository. Normal cleanup is checked and affects only that
process's newly created directory. Separate processes allow parallel CTest runs without shared state.

Search parity recheck (2026-12-02): all five existing suites / 33 cases passed in 0.49 seconds. No additional
permanent tests were added. Search GUI checks used isolated synthetic data; HANDOFF.md records evidence and limits.

## First batch

33 named cases across five suites:

| Suite | Cases | Behaviour protected |
|---|---:|---|
| queue | 7 | Empty queues, invalid edits, repeat/manual navigation, duplicate occurrence identity, 32 seeded shuffle cycles, insertion order, removal and all 125 move/current combinations. |
| userdata | 8 | Settings and collections round trips, 64-bit IDs, Unicode, missing/broken state, legacy themes, failed writes preserving prior data, playlist occurrence edits, artwork lifecycle, history/recents limits and play statistics. |
| library | 5 | Track identity/search keys/defaults, empty snapshots, group counts, cover selection, compilation album artists, spotlight ordering and limits. |
| text-lyrics | 6 | Unicode and malformed UTF-8, natural sorting, formatting boundaries, persisted hash vectors, genre parsing, LRC ordering/offsets/ties, active-line boundaries and text encodings. |
| tags | 7 | Synthetic WAV metadata/padding/truncation/invalid rates, ID3 text encodings and frame bounds, Vorbis comment lengths, file/cover bounds, invalid containers and extension policies. |

The file-based cases are small integration checks alongside pure unit tests. The WAV fixture contains one second
of silent PCM and metadata; it is parsed, never played. The tag tests are representative, not complete coverage
of every format, decoder or malformed input.

The broken-state test exposed an existing Windows bug: `UserData::load()` attempted to rename `state.json`
while its input stream was still open. The production fix closes that stream before the recovery rename.

## Further opportunities from the read-only scan

These are proposals, not implemented tests or approval to build more:

- Persistence: errors after partial parsing, repeated loads, failed final replacement, cache versions and malformed
  cached entries; time-controlled delayed saves.
- Queue: longer mixed-operation sequences and shuffle transitions after many manual insertions/reorders.
- Tag readers: valid FLAC/Ogg/MP4/MP3 fixtures, all supported ID3 variants, embedded lyrics/artwork and a wider
  malformed-file corpus. Use explicit expected results, not just "did not crash".
- Audio: ring-buffer wraparound/stereo ordering and producer/consumer rules; equaliser response, spectrum bounds,
  deterministic headless decode, seek, pause/resume, load failure and end-of-track handling.
- Controller: missing-only queues, more than 64 missing entries, session recovery, load failures and play-credit
  thresholds. A controllable audio/library boundary would avoid requiring a real sound device.
- Library scanning: incremental cache reuse, modified/deleted files, cancellation, overlapping folders and safe
  snapshot publication. These require temporary directory integration tests.
- UI logic: slider limits, disabled input and capture cancellation; layout sizing, fixed columns and breakpoints;
  virtual item recycling, coordinate conversion and hit testing. Some tests need a fake widget host or extracted
  calculations; no UI refactoring is included in this batch.
- Song menus (scan-only follow-up after the UI batch): submenu placement and caption hit testing; stationary
  pointer versus keyboard selection after scrolling; parent focus restoration; popup clamping after resize;
  selectable metadata hit testing and clipboard failure paths. These need a controllable host/COM boundary or
  on-screen integration checks. No additional tests are implemented or authorized by this list.
- Search (scan-only follow-up): cross-field token matching, Unicode, best-score ties after sorting, history's
  eight-row display and persistence, deferred pick/remove lifetime and focus restoration, preserving detail stacks,
  narrow header sizing, album-column breakpoint and recycled highlight reset. Native edit Alt+F4 needs a visible
  integration check with both query text and empty history; headless core tests cannot establish Windows focus or
  helper-window close routing. No permanent tests or UI refactoring are authorized by this proposal.
- Empty/not-found states (scan-only follow-up, 2026-12-02): scanning start/finish without new tracks or a new
  snapshot; list empty/populated transitions; missing-only versus deleted playlists; disappearing/reappearing
  detail keys; stale accessible names/focus after hiding a header; wrapped messages/action rows at minimum size.
  Pure state selection may be tested separately from visible focus, layout and file-picker integration. These
  are proposals only; no new permanent tests were added or authorized by this review.
- Artwork: request deduplication, decode failure, LRU eviction, stale recycled-row callbacks and shutdown with work
  pending. A controllable decoder/bitmap boundary would make the asynchronous cases repeatable.
- Accessibility: disabled/unavailable Invoke/Toggle/Value/RangeValue commands and object lifetime. COM/UI tests
  should supplement the underlying control tests.

Real output-device behaviour, system media controls, taskbar controls, DPI changes, device loss, rendering,
keyboard focus and visible animations still need integration or on-screen checks. They cannot be established by
these core tests. Existing historical audio tests in the WinUI reference have not been ported in this batch.
