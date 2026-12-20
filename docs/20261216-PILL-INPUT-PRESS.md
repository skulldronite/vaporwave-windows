# Sort pill, activation and search polish

Approved batch addresses unbalanced sort capsules, lingering bright press feedback, nearly
invisible append animation, missing character deletion animation and typing cursor flicker.

- TrackSortButton lays out the measured icon/label group centrally, including the selector
  chevron. Direction arrows have a larger balanced vector shape. Animated widths remain.
- Shared card/panel press feedback has a gentler nonlinear attack and 80ms linear release.
  Track rows fade neutral hover/press layers out as the current-track colour enters. A same
  track rebind preserves release motion instead of abruptly resetting its press layer.
- Search single-character append and suffix deletion now wipe from 20% to complete over
  120ms. Multi-character replacement/paste/word deletion remain immediate. Native text and
  caret positions remain authoritative; pending character wipes are not queued. The results
  heading uses the matching reveal pacing.
- Caret blink phase resets on input/focus instead of using a global wall-clock phase.
  After native WM_CHAR, restore the I-beam immediately if the pointer is over this field,
  avoiding a wait for the next rendered frame. No Windows cursor preferences are changed.
- Regression checks cover direction labels' visible margins, prompt press release and
  both entry/deletion glyph intermediate frames, alongside existing transition tests.

Backup/logs: build/scratchpad/pill-input-press-20261216/.

Initial Release and all 23 suites passed (30.48s). Live verification caught a long-label
wrapping case the initial checks missed. Sort labels now always get their measured
single-line layout width, independent of capsule clipping/rounding. Added a rendered
single-line assertion. Final standard Release passed; full CTest 23/23 passed in 28.49s.
No application source changes after the final successful build.

Live desktop checks covered A/Z, Shortest/Longest first, Date added/Newest first,
playlist Name/Songs/Least first, and animated width/label transitions. Long direction
labels remained single-line. Search append, Backspace, rapid entry and Ctrl+Backspace
kept caret/text aligned; sampled input frames showed the caret visible after editing.
Quick track selection, playlist-card navigation and recently-added navigation were
exercised. Rendering tests establish intermediate glyph frames, prompt press release,
word deletion and playing-state transitions. Snapshot sampling does not establish
every-frame pointer visibility or indefinite mouse/key holds; no continuous recording
claim is made.

Cleared search and restored Tracks Title/A-Z and Playlists Name/A-Z sorting. Restored
the user's paused 1 Thing (Radio Edit) at 2:47 and returned to the Playlists page.
Theme settings unchanged. Preserved other work and maximize fix. No commits/staging,
reference/network/Desktop/Android package edits or extra lint/QC runs.
