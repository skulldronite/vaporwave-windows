# Player polish, 17 December 2026

## Scope

- Queue playing-row fill follows the animated player accent, with the existing theme fallback
  when album-art colors are disabled.
- Repeat uses a square native path, retaining its existing state transition and travelling arrows.
  Android was inspected only for the repeat icon reference; no Android code was copied or changed.
- The five-bar FX icon interpolates its active color over 160 ms. Analysis, height response,
  rise/fall and the main FX Studio visualizer are unchanged.
- Press shrinking is disabled only for the requested mini/full-player icons. Other button
  animations, including next/previous click bumps, remain.
- Favorites removal rings grow/fade in and shrink/fade out over 180 ms without changing the
  five-second undo window. Recycled rows clear the previous track's ring state.
- Natural/default sort entries have icons for their ordering type.
- Clicking outside a text field clears focus, except inside its attached suggestions. Opening
  Now Playing also clears search focus/history state, so returning cannot leave a stale dropdown.
- Mellow factory values are 0.90 speed / 0.95 pitch; Rush is 1.20 / 1.05. Existing saved preset
  customizations are preserved. Individual reset controls use the new factory values.
- Playback preset editing uses 0.05 steps for pointer and keyboard. Save and Close live in the
  header; the dialog measures its content instead of reserving a fixed-height footer.
- Closing a modified preset draft through X or Escape offers Keep Editing / Discard. Outside
  clicks cannot dismiss this modal editor. Confirmation reuses the existing backdrop.

## Intro handoff

The previous release was profiled using separate copied preferences and `VW_LAGLOG=1`.
During the reveal the GPU presentation path recorded 118-138 ms stalls, plus one 78 ms paint.
The finished six-layer lettering is now cached before fading, while the library is painted
under the still-opaque intro background to prepare its visible rows before the reveal.
The trace, shimmer and fade durations are unchanged.

The application icon and Now Playing glow are intentionally unchanged.

## Validation

- Optimized x64 release built successfully; all 24 CTest suites passed in 40.64 seconds.
- Updated preset tests cover per-field factory reset, 0.05 quantization, retained drafts,
  X/Escape discard confirmation, active-player synchronization and removal of redundant footer actions.
- Isolated native-GPU UI checks confirmed the queue uses orange artwork color while the theme
  remains blue, blank-sidebar clicks dismiss recent searches, compact preset layout, Mellow's
  factory values, keyboard movement from 1.30 to 1.35, and unsaved-change confirmation.
- The reveal log now shows mostly 16-17 ms frame spacing after lettering preparation, instead
  of repeated 100+ ms presentation stalls. A late artwork update still produced one 26 ms paint
  during this cold-cache run, which also overlapped the automated test run.
- Static size checks and `git diff --check` passed.
- Final follow-up aligns resting repeat arrow tips with the opposite vertical returns, per
  the user's screenshot feedback. It retains the same travelling-arrow animation.
- The follow-up optimized release built successfully, both player control and FX motion suites
  passed again, and the aligned repeat silhouette was checked in both player layouts.
