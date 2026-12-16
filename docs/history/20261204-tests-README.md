Historical checkpoint snapshot, preserved on 2026-12-04. Read the current root documents first.

# Core regression tests

## Expanded autonomous implementation and audit (2026-12-04; authoritative)

The owner approved all further work proposed in chat: multi-DPI/accessibility and visual review;
SMTC startup/cleanup; audio reliability; measured performance; maintained regression tests; media/tag
and library reliability; ARM64/build support; installer/uninstall/file associations/signing readiness.
Implementation, documentation, verification and logical commits are authorized without repeat approval.
This supersedes older scope restrictions on permanent tests and platform/release work for this batch.
Never modify third_party, push/pull, add attribution, or change settled UI choices/default sizes.
Scratch stays outside the project except pause.txt. Code limits remain 450 lines/120 columns.

Owner workflow: defer automated checks and commit gates during implementation (preserve them).
After implementation, restore original gates, run a complete audit, count warnings as errors, correct
all audit findings in a separate implementation phase, then repeat the full audit until 0 findings.
Do not suppress findings, relax checks or claim unavailable hardware/credentials as verified.
A zero finding count must distinguish actual passed checks from blocked/unexecuted coverage.
Compiler warnings-as-errors remain configured; no build/test/analysis runs during implementation.

Starting clean HEAD 1adc963; previous approved parity work is complete. Installed hooks are temporarily
redirected to an empty TEMP directory. Exact original local setting and restoration instruction:
%TEMP%/vaporwave-expanded-work-20261204/restore-hooks.json. Restore previous_value if was_set;
otherwise unset the local core.hooksPath override. Do not delete or alter installed hooks/config.

Work order: platform lifetimes and recovery; maintained deterministic tests and release tooling;
visual/accessibility review and targeted fixes; restore gates and comprehensive audit/correction cycles.
Real multi-monitor/device/power transitions, ARM64 execution and production signing may depend on
hardware or credentials. Record limitations honestly and finish all independent work autonomously.
No new downloads have been performed or are assumed necessary. Beep on completion or needed help.

Implementation checkpoint (2026-12-04, before first expanded audit):
- SMTC owns all WinRT objects and apartment cleanup on its worker; bounded registration retries,
  bounded/coalesced updates, shared command mailbox and restored-track publication are implemented.
- Audio clear/reinitialize/latest-load ownership, decoder reopen/seek handling, finite transport and
  parameter guards, SPSC ring validation and COM lifetime fixes are implemented.
- Library overlap/deduplication, queued latest rescan, cancellation and worker lifetime fixes are implemented.
- Container truncation/bounds and reused-tag output fixes are implemented.
- UI library extraction permits maintained production-component tests. Hidden software-rendered windows,
  disabled/retired accessibility handling, full pointer runtime IDs, system contrast palette and explicit
  graphics-device recovery are implemented. Page construction has measured timing logs.
- Maintained tests cover DSP/ring, audio/controller, scans/cache, container metadata, actual FLAC/AAC
  decoding, responsive/focus/accessibility/DPI rendering, device recovery, SMTC and 10k-track navigation.
- ARM64 build presets and per-user package/install/uninstall/signing tooling are implemented.
- Installer regressions and an audit evidence runner are added. Official existing Alex Brush license was
  downloaded; third_party stayed untouched. Icon font provenance remains a distribution coverage item.
- NONE of these new changes has been built, tested, formatted or analysed yet. No new commit exists.
  Implementation phase is ending; restore the original hooks before the full audit/correction cycles.
- Actual multiple-monitor transitions, physical ARM64/device/power stress and production signing still
  require applicable hardware/credentials; component tests cannot be recorded as those manual passes.


Expanded audit 1 and correction pass (2026-12-04):
- Original installed hooks were restored before the audit. No new source commit exists.
- Both full x64 builds found the same new test typo (Track.genre instead of genreRaw); tests were
  blocked, not run against stale binaries. Production Release executable linked successfully.
- Full analysis completed with findings (not a pass). Findings include const/type/unsigned handling,
  the test typo, shared decoder-factory declaration and defensive WinRT async/factory access.
- Formatting: 117 diagnostics in 18 files, plus seven overlength lines. PowerShell parse: 0 errors.
- Isolated installer without registry integration: 13 assertions passed. Integrated installer exposed
  a PowerShell array-expression construction bug; package creation itself succeeded.
- ARM64 attempted configuration used x64 fallback; correction adds exact target/compiler validation.
  ARM64 tools are not installed; physical ARM64 execution remains unavailable.
- Isolated interactive app at default/minimum 800x600, 96 DPI: visual layout, keyboard search and Tab
  navigation observed. Startup log confirms SMTC ready. Now Playing lacked timely accessibility/focus
  transitions; correction exposes only the active content and restores focus, with maintained tests.
- Correction pass is in progress; commit hooks temporarily redirected again to the preserved empty
  TEMP folder. No verification runs during corrections; restore gates before the next full audit.
- Evidence: %TEMP%/vaporwave-expanded-work-20261204 (audit-1/results.json, audit-1-full-analysis.log,
  audit-1-format.log, audit-1-install-integration.log, audit-1-package.log, gui-audit-1/session JSON).
- Interactive test was closed through its own window. All app data was isolated and volume zero.


Correction pass 1 completed; audit cycle 2 starting (2026-12-04):
- Corrected all recorded const/type/field-name/factory-declaration/format/line-length findings.
- SMTC now validates returned async interfaces and thumbnail factories; artwork storage has a bounded wait.
- Compiler environment validates the exact x64/ARM64 target instead of silently accepting x64 fallback.
- Installer registry array construction and changed-value upgrade preservation are corrected.
- Now Playing publishes visibility changes, moves/restores focus and retires covered background subtrees.
  Keyboard/UIA focus scrolls controls into enclosing viewports. Immediate scrolls update content geometry.
  Beginning a player drag preserves its displayed fraction. A maintained regression covers these behaviours.
- New corrections are unverified at this checkpoint. Restore installed gates, then run cycle 2.
- The first integrated installer failed and is not a pass; its independent no-integration 13 assertions passed.
- Current source is uncommitted. All existing owner approvals remain active; continue autonomously.

## Final approved parity checkpoint (2026-12-03)

The approved functional UI parity sequence is complete. Owner choices remain settled: separate search;
Slowed/Normal/Nightcore FX presets; 800x600 logical minimum with normal Windows scaling; count sorts;
responsive FX/Files; fixed Settings columns; right-side queue grip; no new permanent tests.
The default opening size remains 1280x800. Unrelated features and third_party were preserved.

Deferred implementation commits: 7c2aa45 compact, fa922d7 player, 05e67c2 library, 35d2355 Settings,
0222bd0 presentation, 58f852b drop feedback, 5408005 intro. Final corrections are 12885bf
(analysis/formatting and rejected-drop handling) and 4e2fc99 (responsive controls/cropper).
Original installed hooks are enabled; no check was deleted, suppressed or relaxed. The temporary local
core.hooksPath override was removed before final verification. Normal source commit hooks passed.

Final evidence:

- Warning-free Release builds, including the final square-preview build; resumed build reports no work.
- Existing five core suites /33 cases passed. No core code changed after that result.
- All 5,169 temporary production-object component assertions passed. Breakpoints at 800,1049,1050,
  1119,1120,1280,1600 cover geometry, navigation, lyrics visibility and focus/drag cancellation.
- Measured lyrics virtualization, wrapping, note placeholders, seek mapping, recycling, text metrics,
  queue remove/reorder/missing captions and fixed/custom Settings layout passed component checks.
- Favourite countdown cancellation/removal and next-remaining-song playback passed. Both player
  sliders reconcile idle values after rapid controller changes. Move-only drops cannot open files.
- Explorer's actual IDataObject exposes Play, clears on leaving, opens an exact synthetic file once,
  and rejects move-only sources. This is component evidence; no continuous Explorer drag was captured.
- Intro outlines from the shipped font and rendering across trace/flicker/hold/fade times passed in
  light/dark and minimum/default widths; skip/Alt+F4/input ownership passed. Normal startup completed.
- Isolated GUI checks at 96 DPI covered minimum/default/maximized layouts, compact navigation/player,
  Queue versus Lyrics, synced highlight, plain lyric Ctrl+A selection, volume states, FX navigation,
  fixed Settings columns, long two-line album heading, square cropper resizing/zoom and saving artwork.
- Restored all-files quality checks, including full 118-source clang-tidy, passed. Formatting, limits,
  EOF/trailing whitespace, mixed endings, JSON/YAML and repository checks passed.

Earlier failed runs are retained in external logs and working.patch; they are not passes. Initialization, analysis,
2px title/expand overlap, cached slider state, custom colour overflow and stretched crop preview were
fixed at their causes. A temporary checker frame-clock assumption was corrected in scratch only.
A Windows inherited empty Git-config issue was handled by preserving the same settings in process-local
GIT_CONFIG_PARAMETERS; repository/global Git configuration and hooks were not changed. No push/pull.

Evidence outside project:
%TEMP%/vaporwave-final-parity-component-20261202 (checker, final-results4.log: 5169, final-errors4.log empty).
%TEMP%/vaporwave-final-parity-checkpoint-20261203 (hashes, patch, messages, final documentation drafts).
TEMP logs: vaporwave-final-parity-all-checks-20261203.log, vaporwave-final-parity-resume-build-20261203.log,
vaporwave-final-parity-build7-20261202.log, vaporwave-final-parity-core-20261202.log and source commit logs.
Use isolated %TEMP%/vaporwave-compact-fixture-20261202 and VW_NOREG=1 for any necessary app work.
The test app was closed normally. Never assume old process/window handles remain valid.

Limits: other DPI scales and real cross-monitor transitions, full Narrator/high-contrast sessions,
touch/precision touchpad and prolonged audio/device-loss stress remain untested. Temporary component
checks are not committed tests or complete platform coverage. Lazy-page prewarming remains a measured
performance proposal, not a missing functional feature. SMTC cleanup, performance, ARM64 and packaging
are separate scopes. No further unrelated implementation is authorized by this checkpoint.

Recommended next step: a separately approved multi-DPI and accessibility verification batch, then the
already documented SMTC startup/apartment-cleanup bug. Keep logical commits; never push/pull or add
co-author/attribution. Beep on completion or when help/input is required. Keep documentation current.

Older dated checkpoints below are historical; use this checkpoint and the final parity checklist first.

## FEATURE IMPLEMENTATION PHASE FINISHED; RESTORE CHECKS NEXT (2026-12-02)

Implemented under the owner's explicit deferred-check workflow (none of these has a verification pass yet):
- Compact layout: 7c2aa45; workflow documentation: 5282049.
- Player volume/queue/lyrics/FX shortcut: fa922d7.
- Library sort controls/favourite continuation: 05e67c2.
- Fixed Settings columns: 35d2355.
- Pending logical source commits: larger responsive detail headers / two-line titles / accent spaced kind
  labels / artist icon link / dice Shuffle, cropper 1-6x with title/hint/centred zoom, sidebar reference icons
  and label weight, 14px fading slider thumb; Explorer drag helper with Play drop description; startup intro.
- Intro uses shipped Alex Brush outlines (capital 1.05x on shared baseline), flattened curves, -15-degree
  tilt, contour tracing, six glow layers, dark gradient/light pink, 1100ms trace +225ms flicker +200ms hold
  +350ms fade. Resize/DPI geometry remains logical. Click/Escape/Space/Enter skips; closing destroys it.
  skipSplash and all -- test runs bypass it; no downloads/assets/third_party changes. Native edit controls
  stay hidden while intro owns input; shell content paints beneath the fade and becomes interactive at finish.
- Owner-approved extras retained: six song sorts, responsive FX/Files columns, player tempo shortcuts,
  navigation keys, toasts, opening/minimum sizes. Lazy-page prewarming remains a performance proposal
  requiring measurement, and unrelated SMTC/audio/performance/packaging/test-expansion work stays outside scope.

Next save the remaining logical source commits, restore the exact original hooksPath from
%TEMP%/vaporwave-deferred-quality-20261202/restore-hooks.json, then run final formatting/limits, Release,
33 core cases, full installed all-files checks/analysis and temporary component/isolated GUI coverage.
Fix every finding at its cause. Keep documents current. Do NOT claim final completion until checks are
restored and verification finishes. No new permanent tests were created.


## REMAINING PARITY IMPLEMENTATION IN PROGRESS (2026-12-02)

Player parity is saved in fa922d7; checks intentionally deferred. Current additional edits implement
favourite countdown playback continuation, the shared labelled sort chips/capsules on Tracks/Favourites
and group grids, right-hand selected-menu checks/accent labels, album Artist-sort scroll letters,
55-percent inactive favourite hearts, and the reference dice tooltip. Settings sections now have explicit
column assignments (Appearance/About left, Library/Default player/Shortcuts right), with original narrow
reading order retained; FX Studio/Files keep their owner-approved responsive columns.
These edits are not yet verified or committed. Detail styling, cropper/sidebar/drop presentation and intro
remain implementation work. Quality checks/hooks stay disabled until feature completion. Do not claim passes.
Git emitted LF-to-CRLF notices when adding the new lyric files; those working files were normalized to CRLF.


## PLAYER PARITY IMPLEMENTED; VERIFICATION DEFERRED (2026-12-02)

Player implementation is ready for its logical source commit, with no quality pass claimed. Changes:
- Shared VolumeButton draws a speaker and animated three-bar/mute-cross icon in both player surfaces.
  Thresholds are 0/30/70 percent, unlit bars 25 percent; shared button tint/press/focus handling remains.
- Queue shortcut always opens Queue; Now Playing gains an FX Studio shortcut and directional cover entry.
- Queue remove cross precedes the right-hand grip, with names/tooltips, keyboard Alt+Up/Down reorder,
  a missing-file caption, stale-art token guard, and Clear upcoming delete icon.
- New SyncedLyrics measures wrapped 24px/650 centred rows, retains viewport virtualization, uses 42-percent
  inactive ink / accent active ink, music-note blanks, click/keyboard seek and measured follow positions.
- Plain lyrics are centred 18px/500 with 30px spacing and selection/copy. Shared TextStyle cache keys include
  optional lineHeight; its zero default preserves existing spacing. SelectableText can reset selection on track changes.
- No-lyrics panel includes the lyrics icon, title and sidecar/tag hint inside a centred scrollable body.
No build, tests, analysis, formatting or GUI checks have run for this player implementation. Compact layout
also remains unverified. All checks/hooks remain temporarily disabled under the owner's explicit workflow
change, with original hook configuration saved externally as documented below. Next: remaining parity gaps,
then intro, then restore checks and verify/fix all deferred features. No permanent tests were added.


## PLAYER CONTROLS IMPLEMENTATION IN PROGRESS; CHECKS DEFERRED (2026-12-02)

Compact source is 7c2aa45; its documentation/workflow checkpoint is saved. The next approved player
control changes are applied but not yet committed: shared animated volume speaker/bars/mute morph,
0/30/70 percent thresholds and 25-percent unlit bars; both player surfaces use it. IconButton gains a
protected glyph painter so its input/focus/press/tint behaviour stays shared. Queue now always opens
Queue, and Now Playing has an FX Studio button connected through Shell navigation. Cover slide direction
now follows backward/forward queue position. Queue-row and lyrics work follows within this player stage.
No quality checks are running or claimed for these edits. All verification waits until feature completion
under the latest owner instruction; hooks remain temporarily disabled with the restoration record above.

## OWNER QUALITY-CHECK DEFERRAL RULE (2026-12-02; ACTIVE)

The owner explicitly changed the workflow: temporarily DISABLE (do not delete) quality checks and
commit hooks; finish all approved feature implementation first, then ENABLE all checks, perform full
verification and fix every finding before declaring completion. This supersedes earlier instructions
to run analysis/tests/formatting/normal hooks at each batch during this implementation phase.
Necessary compilation remains available; compiler warning/error policies have not been relaxed.
Do not claim unverified features are verified. Keep logical implementation commits and record that their
checks are deferred. No new permanent tests, downloads, unrelated changes, third_party modifications,
push/pull or attribution lines are authorized. All prior scope/design/isolation/size/beep rules remain.

Git hooks are temporarily switched off through repository-local core.hooksPath pointing to an empty
external directory. Original setting and exact repository identity are saved in:
%TEMP%/vaporwave-deferred-quality-20261202/restore-hooks.json.
At final feature completion, restore previous_value if was_set is true; otherwise unset only the local
core.hooksPath override. Preserve installed hook files and .pre-commit-config.yaml. Then run the complete
installed checks over all files, Release build, existing core tests and appropriate temporary component/
isolated GUI verification for all deferred batches. Fix causes, never suppress or relax checks.
Do not leave hooks disabled when claiming the approved work is finished. Keep this restore record safe.

Spotlights are already fully verified and committed (0e3d2fe / 4944a81). Compact layout has four source
files saved in implementation commit 7c2aa45 (hooks intentionally disabled under this rule). Its initial build found a shadowing parameter in ShellBody::adapt; renamed it to
availableWidth at the cause. A successful compact build is still pending. Formatting/limits completed
before this new rule; compact analysis/component/GUI/full hooks are now deferred, not claimed passed.
Continue compact implementation, then player polish, remaining parity, intro and final parity review;
perform the restored complete verification only after feature implementation is complete.

## COMPACT LAYOUT IMPLEMENTED; VERIFICATION DEFERRED (2026-12-02)

Spotlights are complete: source 0e3d2fe, documentation 4944a81; all applicable installed hooks passed.
The clean tree was verified before applying four reviewed compact-layout drafts: Shell.cpp,
ShellInternal.h, PlayerBar.cpp and PlayerBar.h. Below 1120 logical pixels the sidebar is 76 pixels,
LIBRARY/visual labels collapse, full accessible names and compact tooltips remain. At 1120 and above
its previous 232-pixel layout returns. Below 1050 the player hides mute/volume, cancels their focus/
capture and reclaims that space while retaining tempo, transport, seek, heart, lyrics and queue.
Default/minimum window sizes are unchanged. No compact verification pass is claimed yet.

Source commit: 7c2aa45. Its hooks were intentionally disabled under the newer owner rule above.
Next: implement player polish. Defer Release rebuild, boundary/geometry/focus/capture/lyrics assertions,
isolated GUI and full checks until all approved features are implemented. No compact pass is claimed.
Core remains unchanged since the completed 33-case spotlight run. Broad approval covers this work.
Draft/checker/fixture: %TEMP%/vaporwave-compact-draft-20261202, vaporwave-compact-component-20261202,
vaporwave-compact-fixture-20261202. Checker is prepared but has NOT run. Private copied synthetic WAVs
and a three-line timed LRC sidecar are isolated, VW_NOREG=1 and volume zero required. No permanent tests.
Keep tracked files frozen during builds/hooks; all warnings/findings fail. Later player polish follows.

## SPOTLIGHT SOURCE COMMITTED; COMPACT LAYOUT NEXT (2026-12-02)

The approved spotlight batch is saved in source commit 0e3d2feda7cfcd172a53a8f7f3862f4da2e63f68.
All normal installed hooks passed, including full first-party C++ analysis. No bypasses.
All nine source hashes match the verified pre-hook snapshot. This documentation checkpoint follows.
Recently added / Most played / Recently played tiles precede Your playlists in one shared scroll tree;
responsive wrapping, cached detail pages, counts/duration, Play/dice Shuffle, first-song artwork and empty
messages are implemented. Most played artwork has hover Play, keyboard focus/Enter and the 0-2.2 percent /
2600 ms pulse. Current-query playback and stale artwork callback guards are retained. Empty artwork is an
image, not an actionable button. Shared Button::setEnabled resets focus/capture/press/hover/dice state;
disabled controls paint at 40 percent opacity and reject input. Default/minimum opening sizes unchanged.

Completed verification:
- Final warning-free Release build: %TEMP%/vaporwave-spotlight-disabled-final-build-20261202.log.
- Five existing core suites / 33 cases passed earlier; unchanged core did not require another run.
- Final three-source focused analysis passed: vaporwave-spotlight-disabled-final-analysis-20261202.log.
  Earlier five spotlight source scans passed. Installed full commit analysis also passed; see
  %TEMP%/vaporwave-spotlight-source-commit-20261202.log.
- Final production-object checker: 112 assertions, exit 0, empty stderr; component directory
  %TEMP%/vaporwave-spotlight-component-20261202/disabled-final-results.log and disabled-final-errors.log.
  Covers membership/limits, refresh, empty recovery, Back, current-query artwork, header sizes and disabled
  button Invoke/key/pointer/focus/cancellation/reenabling. No permanent tests added.
- Isolated GUI at 96 DPI: populated default/minimum/maximized, dark/light; shared scroll, picture and keyboard
  navigation, weighted Most played and timestamp order, Play/Shuffle, hero hover/Enter, album menu/Back.
  Final correction retest: all three empty pages fit at 800x600/light; disabled Play/Shuffle ignore clicks,
  Most played empty art is nonactionable, Recently played also fits maximized; populated Play starts
  Synthetic 06 and completed dice Shuffle starts Synthetic 05. Normal shutdown, zero underruns.
  Fixture/evidence: %TEMP%/vaporwave-spotlight-fixture-20261202, populated-evidence.json and GUI session logs.
  VW_NOREG=1 and volume zero used throughout. Synthetic metadata caches do not test fresh tag parsing.

Interrupted/rejected attempts are not passes: declaration parameter mismatch corrected at cause; a running
Vaporwave locked the executable during one link attempt, then closed normally before successful rebuild.
Initial hidden fixture had no targetable window and was identity-checked/stopped before visible restart.
One checker invocation while the GUI was running forwarded to the existing instance and ran no assertions;
the exclusive final invocation above actually ran all 112. No suppressions or relaxed checks.
Exact pulse amplitude was reviewed in code/frame-loop, not instrumented visually. Other DPI/cross-monitor,
Narrator, touch/IME and forced decoder races remain untested. No standalone SMTC repair claimed.

Next: save this approved documentation checkpoint, then automatically continue compact sidebar/player.
Four external drafts, a not-yet-run component checker and private synthetic-lyrics fixture are prepared in
%TEMP%/vaporwave-compact-draft-20261202, vaporwave-compact-component-20261202 and
vaporwave-compact-fixture-20261202. No compact source is applied yet. Broad approval includes
verification and logical commits; no repeated approval needed. Keep tracked files frozen during hooks.
Latest source snapshot/hashes: %TEMP%/vaporwave-spotlight-commit-checkpoint-20261202. No old patch to reapply.
Never modify third_party, push/pull or add attribution; 450 code lines/120 columns; warnings/findings fail.
Beep when finished or needing the owner. Earlier progress passages below are historical where superseded.

## PLAYLIST POLISH COMMITTED; SPOTLIGHT NEXT (2026-12-02; latest state)

Playlist source commit: d724e67bd416b7caa74005af322180dc1ec848bf (Polish playlist actions and artwork parity).
All normal installed source hooks passed, including full 112-source first-party C++ analysis; nothing bypassed.
Exact source and document hashes matched the pre-hook checkpoint after normal unstaged-file restoration.
No historical patch needs applying. Genre commits f5c8fef and b07274a remain complete; do not restart them.
This separate documentation checkpoint follows the playlist source commit under existing broad approval.

Implemented in six source files: PlaylistActions.h/.cpp, ArtDialogs.h/.cpp, PagesDetail.cpp, PagesGroups.cpp.
Shared current-ID Rename/Delete; header Rename/confirmed Delete/back; dark-disc artwork pencil with tooltip
and keyboard focus; shared Choose from songs / Choose an image... / conditional Remove artwork menu;
empty/missing-only Add some songs first guidance; immutable picker snapshot and current identity/membership
checks; obsolete artwork callback guard; cropper deletion guards. Cards show stored count and available-song
duration, first valid fallback cover, hover Play, random-start Shuffle, and icons on all menu actions.
Existing Artwork button, Name/Songs sorting and cropper 1-4x behavior retained. Default/minimum size unchanged.

Verification:
- Final warning-free Release build: %TEMP%/vaporwave-playlist-callback-final-build-20261202.log.
- Existing five core suites / 33 cases passed in 0.35 seconds; core unchanged since that pass.
- Final corrected production checker: 220 assertions passed, exit 0, empty stderr. Evidence under
  %TEMP%/vaporwave-playlist-component-20261202/callback-final-results.log and callback-final-errors.log.
  Includes 48 Shuffle trials, queue identity/order, stale picker/member/library/deletion guards, latest names,
  cancellations/back exactly once, card count/duration/hover, empty actions and three header widths.
- Isolated GUI: 96 DPI; 800x600 minimum, 1280x800 default, 1600x860 maximized; dark/light. Header/actions fit,
  rename persisted, delete Cancel/confirm/back passed; menu icons and Shuffle passed (six valid songs,
  Synthetic 06 first, missing track excluded). Empty/missing-only artwork toasts without a blank picker.
  Native image picker, crop zoom/save, artwork selection/removal passed; saved PNG verified 512x512.
  Tab/Shift+Tab focus and Enter pencil menu passed. Normal Alt+F4 shutdown, zero audio underruns and media
  transport controls ready observed. Saved fake state matches rename/deletion/artwork actions.
  Evidence: %TEMP%/vaporwave-playlist-fixture-20261202/gui-final-evidence.json, gui-data/state.json and log.
- Normal commit hooks passed: %TEMP%/vaporwave-playlist-source-commit-retry-20261202.log.

Rejected runs are recorded, not passes: preserved draft mtimes initially skipped PagesDetail and the checker
caught missing pencil; refreshed timestamps, rebuilt and relinked. First full scan found seven explicit-null
and callback-copy findings, all fixed at cause. Focused follow-up found one further callback copy; Back now
owns its callback and deletion retains that action. Final focused scans/build/checker and installed full scan
passed. Git's five-document LF/CRLF checkout conversion was verified as content-identical and normalized.
No suppressions, relaxed checks, permanent tests or third_party changes. Other DPI/cross-monitor, touch,
Narrator/IME and forced decoder races remain untested. Historical genre SMTC diagnostic is not repaired here.

NEXT: continue approved Recently added / Most played / Recently played spotlight stage automatically.
Seven external source/header drafts and verification-plan.txt exist at
%TEMP%/vaporwave-spotlight-draft-20261202; no spotlight source applied to project at this checkpoint.
All five draft implementation files compiled warning-free; 96 preliminary external component assertions
passed (draft-results.log, empty draft-errors.log, exit zero). A draft integer-grid-layout analysis finding
was clarified with explicit discrete row/column indexes; final draft analysis status must be checked freshly.
These are preliminary external results, not final production/GUI verification. Fixtures prepared at
%TEMP%/vaporwave-spotlight-fixture-20261202 (component-data/gui-populated/gui-empty); never use real data.
Integrate fresh file bytes/timestamps after this documentation commit. Rebuild, core, final production
component/GUI verification, normal hooks and logical commits remain necessary for that next batch.
Broad approval covers later compact layout, player polish, remaining parity, intro and final review.
Keep tracked files frozen during builds/hooks; warnings/findings fail; 450 code lines/120 columns; isolated
data with VW_NOREG=1 and zero volume; scratch outside project; never push/pull or add attribution.
Beep when finished or needing the owner. Earlier checkpoint/WAIT text below is historical where superseded.

## RESUMED GENRE CHECKPOINT (2026-12-02; authoritative current state)

The owner resumed the approved parity sequence. Genre sorting is saved in source commit f5c8fef9870edf1652d9edd23a4c72747cd6aecc:
Add genre detail sorting and responsive actions. All normal installed commit hooks passed, including the full
111-source first-party analysis, formatting, size limits and preliminary checks. Nothing was bypassed.
Commit log: %TEMP%/vaporwave-genre-resumed-source-commit-20261202.log. The earlier interrupted scan is historical.
The const-correctness finding was fixed in declaration/definition before this successful scan.

Completed verification remains: warning-free final Release build, five core suites / 33 cases, 427 temporary
assertions against final Release objects, and isolated GUI at minimum/default/maximized sizes at 96 DPI.
Those finished checks were not repeated unnecessarily. Source hashes still match the authoritative pause
snapshot after the commit; pre-commit restored all five unstaged documents normally. No old patch needs applying.
Six source files: DetailHeader.h/.cpp, TrackSortControls.h/.cpp, PagesDetail.cpp and PagesSearch.cpp.
Genre retains six sorts and meaningful directions, displayed-order Play, membership-only Shuffle, cached state,
refresh/recovery and no playback on sorting. Search shares the controls without changing matching/history.
Detail actions wrap at minimum width. Default 1280 x 800 and minimum 800 x 600 logical sizes stay unchanged.

This separate approved documentation checkpoint follows the source commit. NEXT: continue playlist polish under
the existing broad approval, including implementation, verification, documentation and logical commits; no new
approval question is required. Tracked files stay frozen during hooks/builds. No permanent tests authorized.
The later approved stages are three spotlight lists/pages, compact layout, player polish, remaining parity gaps,
intro animation and final parity review. Unrelated SMTC repair, performance, packaging and downloads stay later.

Playlist preparation is still EXTERNAL ONLY at this checkpoint: %TEMP%/vaporwave-playlist-draft-20261202 contains
six reviewed draft files; no playlist code is applied to the project yet. Revised external checker ran and
passed 212 assertions (exit 0; empty stderr), including corrected Shuffle membership/start-song expectations.
Evidence: %TEMP%/vaporwave-playlist-component-20261202/revised-draft-results.log and revised-draft-errors.log.
This is preliminary draft coverage, not final production verification. Afterwards the artwork pencil was fixed
to a filled dark-disc IconButton for white contrast in both themes; final build/component/GUI checks are pending.
Drafts pass explicit project formatting and 450-line/120-column limits before that small paint-style correction;
rerun applicable checks after integration. Current and matching WinUI detail/group/artwork files reviewed fully.
Isolated GUI fixture now has populated, empty and missing-only playlists; gui-fixture-plan.json records IDs,
duration and image. Fixtures and scripts remain under %TEMP%; VW_NOREG=1 and volume zero are mandatory.

Known limits remain: other DPI/cross-monitor, touch/Narrator/IME and forced artwork decoder races are untested.
The genre GUI log reports the known media-control registration conflict, not an SMTC pass; repair is outside
scope. Generic sort-menu right checkmarks/detail-header styling remain later parity work.
Keep scratch outside project except pause.txt; never modify third_party, push/pull or add attribution lines.
Every warning/finding fails: fix causes without suppressing or relaxing checks. Code max 450 lines/120 columns.
Keep documents current, beep when finished or needing help, and proactively recommend next steps.
All older pause/current/WAIT passages below are historical where superseded by this section and broad approval.

## Historical genre verification before the final source commit (2026-12-02)

Genre implementation and behavioural verification are complete; normal commit-time analysis retry is pending.
The initial full 111-source scan found one misc-const-correctness issue in ShowTrackSortMenu: its read-only
anchor was mutable. Corrected declaration/definition to const Button&, rebuilt without warnings and reran all
427 assertions against final Release objects successfully. Core is unchanged; its completed 33 cases remain valid.
The first commit was blocked correctly and created no commit; no finding was suppressed or check relaxed.
Six source files: DetailHeader.h/.cpp and TrackSortControls.h/.cpp (new), PagesDetail.cpp and PagesSearch.cpp.
Genre pages offer Title, Artist, Album, Date added, Length and Year, initially Title ascending. Direction labels
match the key; changing the key retains direction. Cached page state survives Back/search and library refresh.
Play/row Play use displayed order; Shuffle uses the same membership. Sorting does not start playback.
Search reuses the extracted controls without changing matching, best-result highlighting or history behaviour.
Detail actions measure and wrap into extra rows when needed, retaining usable song space at 800 x 600.

Completed: warning-free final Release build (vaporwave-genre-final-build-20261202.log), existing five suites / 33 core cases
(vaporwave-genre-core-20261202.log), formatting and limits, and 427 external temporary component assertions
against final Release objects (vaporwave-genre-component-20261202/final-results.log; empty final-errors.log). Assertions
cover all six explicitly expected sort permutations in both directions and ties, every popup choice, captions,
header/row queue identity, Shuffle membership, three layout widths, refresh/reindex/missing/recovery/focus,
retained selection and Search/artist regression. No permanent tests were added. Compiler/link flags remain
production warnings-as-errors; external compile/link logs are in that component directory.

Isolated GUI passed at 96 DPI, default/minimum/maximized sizes: six menu choices, long direction captions,
minimum header fit, visible keyboard focus/Enter reversal, correct row More menu placement, header Play starts
the first displayed song, Search Length sorting/direction/highlighting and clearing Search restores genre order.
GUI closed normally with zero audio underruns. The initial session logged the known media-control service
registration conflict; this is NOT a media-control pass. A fresh hidden standalone follow-up reproduced the registration conflict (standalone-attempt.log);
its invisible test process was identity-checked and stopped after the bounded follow-up. No SMTC pass claimed;
standalone SMTC repair remains outside this authorization. Do not alter unrelated platform code to hide it.
Fixture and original session log: %TEMP%/vaporwave-genre-fixture-20261202 (gui-session.log).
Metadata is injected into isolated caches backed by existing synthetic WAVs, not fresh tag parsing coverage.
Other DPI/cross-monitor, touch/Narrator/IME and forced artwork races remain untested. Generic sort-menu visual
checkmarks and remaining detail-header visual differences remain later parity work; do not claim full parity.

Next: finish normal installed source commit hooks, verify source integrity, save the documentation checkpoint
with the actual source ID, then automatically continue the authorized playlist-polish stage. Broad approval
covers verification and logical commits throughout the eight-stage sequence; do not ask again for those.
Keep tracked files frozen while hooks run. No historical pre-commit patch needs restoring.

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

## Expanded correction pass 2 and audit 3 (2026-12-04)

Audit cycle 2 did not pass: a new UI test had an integer-to-float warning, static analysis
found one WinRT SDK result-access path, and integrated uninstall exposed pre-existing REG_NONE
restoration. Both test runs were blocked by failed builds, not run against stale executables.
Formatting, limits and PowerShell parsing had zero findings in cycle 2.

Corrections are implemented: explicit float test geometry; validated public ABI async result access;
fully typed, preflighted and idempotent registry restoration; and output-frame-based listening credit
instead of UI elapsed time. A maintained regression covers UI stalls/loading and actual delivered audio.
Audio failure publication now completes transport/error state before releasing the loading flag.
The failed installer fixture was recovered and its owned temporary directory is absent.

No expanded commit exists yet. These corrections are not verified at this checkpoint. Original
installed hooks are being restored for audit 3. Keep tracked files frozen throughout checks.
Evidence: %TEMP%/vaporwave-expanded-work-20261204/audit-3. Actual hardware/DPI/signing limitations
remain separate and must not be counted as passing coverage. Existing broad authorization continues.
## Expanded audit 3 complete; correction pass 3 (2026-12-04)

Release and Debug builds passed without warnings. Each configuration passed 61 of 62 maintained
cases; only the new listening-clock case failed because it slept once per simulated output block.
The corrected test waits only for decoder refill, preserving the same six-second audio requirement
and five-second deadline. Full 128-source analysis found one redundant nested controller condition;
that condition is merged without changing behaviour. No suppressions or relaxed checks were added.
Integrated installation passed 15 assertions, including preserved original registration after upgrade
and uninstall. Local unsigned packaging passed. Formatting, installed-scope limits and PowerShell
syntax passed. No expanded commit exists. Correction pass 3 is complete but not yet verified.

Isolated GUI at 96 DPI passed default and 800x600 player layout, keyboard focus-ring traversal,
covered-background accessibility retirement and restored content after close. Playback advanced
through multiple synthetic tracks on the real default output at volume zero; shutdown logged zero
underruns. Test app closed normally. Sky requires foreground activation before reliable capture here.
Windows Settings starts as a process but exposes no targetable window; actual OS scaling changes
remain unverified. One physical monitor, ARM64 tools/runtime, signing credentials and icon-font
provenance limitations remain recorded separately. Do not count those as passed coverage.

Original installed hooks are being restored before audit 4. Freeze tracked files during all checks.
Evidence: %TEMP%/vaporwave-expanded-work-20261204/audit-3 and gui-audit-3; next audit-4.
