# Queue, search and interaction polish

Approved batch, 2026-12-15. Implementation and verification complete.

- Prepare Queue or Lyrics before mini-player entry, with no concurrent panel/body transition.
- Keep Queue/Lyrics tabs and replace the duplicate Queue heading with the song count.
- Stop resetting queue position during lyrics refresh. Preserve rows when the count is unchanged,
  and smoothly reveal a new current track only when it is outside the viewport.
- Interpolate protected cover colour roles, rather than applying stepped contrast corrections to
  every intermediate cover colour. Include the lyrics control in the shared transition.
- Move shortcut editing to a heading pencil and balance names/keycaps across two responsive columns.
- Draw a vector sort-direction arrow and animate direction text and capsule width across shared uses.
- Add held press and cancelled-release feedback to track rows, cover cards and clickable panels.
- Keep favourite hearts using a hand cursor through the countdown and recompute after row movement.
- Keep spotlight covers stationary and animate only their hover overlay.
- Animate changed search glyphs and the live result-title suffix without delaying native input,
  selection, paste, IME or results. Native edit-host architecture remains unchanged.

No references, normal preferences,
Desktop packages, staging or commits modified. Lint/QC remains paused.

Verification:

- Standard Release build succeeded, including the cursor follow-up found during native testing.
- Final full CTest rerun passed 23/23 processes, 142 cases with zero failures, in 26.21 seconds.
- The first final run had an intermittent existing audio seek-target failure. That suite then passed
  five consecutive runs without source changes, followed by the clean full rerun above. Audio source
  and test expectations were not changed for this batch.
- Native scratch-preference checks covered Queue entry, track changes, shortcut layout and its pencil,
  search editing/deletion, sort controls and Favorites hover. Queue/search DXGI recordings were reviewed.
- Cursor regression sends WM_MOUSEMOVE without a synthetic follow-up WM_SETCURSOR, checking immediate
  inline-heart hand selection, removal countdown and leaving the moved row. WindowInput now applies
  the chosen cursor after dispatch; WindowRender also applies it after stationary-pointer layout refresh.
- Isolated test instance PID 620 closed normally after verification. No test app or recorder remains.

Executable: `build/release/Vaporwave.exe`. Logs: `build/scratchpad/queue-search-20261215/`.
