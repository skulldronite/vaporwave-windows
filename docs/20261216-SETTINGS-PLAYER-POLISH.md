# Settings and player polish

Approved 2026-12-16, implementation and verification complete.

- Remove the separate default-art settings/tile. Missing artwork follows the app accent.
- Compact Artwork cache: cached artwork total, limit selector, confirmed clear action. No forced
  column balancing, category breakdown, drive meter or persistent explanatory filler.
- Replace Files destination with a sidebar open-file action. Retain drag/drop and external playback,
  add customizable Ctrl+O shortcut. Remove the obsolete Files page; old --dest files falls back to Tracks.
- Animate shared held-press feedback with an accent wash and inset outline, no geometry/text scaling.
  Make Favorites hover entrance/exit readable. Preserve capture, cancellation and removal cursor fixes.
- Use neutral Shuffle buttons and persist an optional charcoal card surface setting below Visualizer
  gradients. Keep white cards as the default, with themed details and the approved deal animation.
- Search uses the shared playlist play-icon control. Search input and live result titles use a fixed
  glyph wipe instead of opacity/position effects, without delaying editing/results.
- Track Information uses path-adjacent copy/Explorer icons and a header close control.
- Queue/Lyrics has one contextual destination: Lyrics, or Back to queue. Hide it when no lyrics
  exist. The Queue entry opens Queue predictably; Lyrics shortcut enters Lyrics. Preserve immediate
  panel preparation for mini-player pull-up and animated switching within the open player.
- Contextual destination follows protected artwork ink. Keep role interpolation at frame time and
  distribute colour change more evenly with smoothstep instead of the previous steep easing.

Use one standard Release rebuild, full CTest and isolated native checks. Preserve existing work,
normal preferences, maximize edit-host fix, reference projects and Desktop packages. No staging,
commits or lint/QC. Verification results to follow.

## Native verification

Isolated scratch preferences, three local audio fixtures with red, blue and missing artwork.
Checked compact cache layout at 1280 and maximized 1600 width, clear confirmation (cancelled),
new dark-card toggle, accent-following missing artwork, neutral Shuffle buttons, compact search
Play control, live search typing/deletion, contextual Lyrics/Back to queue navigation, hiding the
link on a track without lyrics, live artwork tint, path-adjacent track-information actions and
header close, sidebar file picker and Ctrl+O (both cancelled), and Favorites hover. Normal
preferences were not used. Test fixture corrections required follow-up standard builds.

The first CTest run found a stale Files-navigation expectation and an unsynchronised player
fixture. Navigation was corrected; the player fixture now advances the opening frame and ticks
the initial no-lyrics state before changing availability. No app-code changes followed the
initial successful Release build. The corrected full suite passed.

A second DXGI recording captured 265 frames over 10 seconds after build load ended. The
red-to-blue player transition was inspected in a contact sheet and sampled through intermediate
red/purple/blue frames. Capture cadence is not a display-refresh benchmark. Recording and sheet:
uild/scratchpad/player-polish-20261214/settings-player-colour-final-20261216.*.

## Final result

Standard Release build passed (uild-final-fixture.log). Full CTest passed 23/23 suites,
142 cases, zero failures, in 25.66 seconds (	ests-complete.log). No test thresholds
were relaxed. Both isolated native instances were closed normally; no recorder remains.
Final executable: uild/release/Vaporwave.exe. Android, deprecated references, normal preferences
and Desktop packages were untouched. No staging, commits or lint/QC.
