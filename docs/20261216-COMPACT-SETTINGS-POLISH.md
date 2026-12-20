# Compact Settings and interaction polish

Approved 2026-12-16. Implementation and verification complete.

- Remove the Shortcuts explanatory footer and its layout space.
- Place cache size and right-aligned Cache/Clear Cache controls on one row.
- Move file opening from sidebar to an Audio files setting in Default player. Keep Ctrl+O
  and drag/drop. FX Studio now sits immediately above Settings.
- Shared held-press feedback is an animated neutral surface, without an accent tint or outline.
- Sort selectors use explicit icon/label/chevron spacing, a vector chevron and animated measured
  width for both selector and direction capsules. Remove Unicode spacer-label padding.
- Search glyph reveal starts 70% complete and finishes in 70 ms. Animate the search caret over
  the same short interval on typing/deletion; selection/navigation/IME remain native and immediate.
  Apply the reduced reveal to the live Results title too.

Updated existing navigation, cache-layout and sort-motion coverage before the single standard
Release build. Standard build.ps1 Release build passed. Full CTest passed 23/23 suites,
142 cases with zero failures, in 26.78 seconds. Logs are under
build/scratchpad/settings-polish-20261216/.

Native scratch-instance checks at 1280 and 1600 pixels verified compact cache alignment,
file picker opening/cancellation, Shortcuts footer removal, sidebar spacing, sort selector
spacing and resizing, neutral press cancellation, and immediate search typing/deletion.
Reviewed the 420-frame interaction recording. Closed the isolated test instance normally.
No app, recorder, build or test process remains pending from this verification.

Preserved other changes, normal preferences, Android, reference and Desktop builds.
No staging, commits or lint/QC. Executable: build/release/Vaporwave.exe.
