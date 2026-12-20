# Fractional text motion and compact favourite celebration

Approved 2026-12-15: address subtle text shifting during menu transitions and scrolling;
give the mini/full-player favourite heart more life with small local visual particles.

Implementation:
- Painter uses D2D1_DRAW_TEXT_OPTIONS_NO_SNAP for text layouts, so the baseline follows the
  page's fractional transform instead of snapping independently to device pixels.
- RowCache retains the parent's fractional translation and uses linear sampling for cached
  surfaces, removing its independent whole-pixel rounding. Cached rows remain enabled.
- Heart activation has a 620 ms anticipation/spring pulse with slight tilt, and eight staggered
  tiny dots/diamonds. The effect is clipped to the existing button. Unlike contracts over
  300 ms. No sound is added; the requested effects are visual. Track changes still do not
  trigger a favourite celebration.
- Regression: alpha centroid follows quarter-pixel motion for both live text and cached text;
  heart intermediate rendering, interruption, final state, and particle containment checked.

Direct2D reference: https://learn.microsoft.com/en-us/windows/win32/api/d2d1/ne-d2d1-d2d1_draw_text_options
The documented NO_SNAP flag is recommended for animated text.

Standard Release build running. Results and isolated native checks pending. No staging,
commits, lint/QC, reference changes, normal-data changes or Desktop beta updates.

First Release build succeeded; initial full CTest found one failure in the new fractional-motion
case (all other processes passed, including heart checks). Disabling baseline snap alone is not
sufficient with default vertical glyph coverage. Added natural symmetric antialiasing to the
main context and copied the same rendering parameters to the row-cache context. Preserve system
gamma/contrast/pixel geometry. Log the measured step in failures. Standard Release retry pending.

Final validation, 2026-12-15:
- Revised standard Release build passed (/W4 /WX, optimized linking).
- Full CTest passed all 23 processes, 136 cases, zero failures in 26.88 seconds.
  Logs: build/scratchpad/text-heart-20261215/build-retry.log and tests-retry.log.
- The previously failing fractional text-motion case now passes with symmetric antialiasing:
  quarter-pixel movements tested for live and cached glyphs, without relaxing the thresholds.
- Isolated interactive GPU checks: settings scroll down/up, transition to Tracks, mini-player
  favourite activation, full-player unlike/like and settled state. Text remains readable.
- Desktop DXGI captures: player-polish-20261214/text-heart-final.avi and heart-final.avi.
  Reviewed scroll transition sheet and cropped heart sequence. Tiny local particles visible,
  effect settles, no spill into surrounding controls. No claim of reproducing every original
  subtle text-shift scenario on every DPI or GPU; the identified pixel-stepping path is covered.
- Closed isolated test player. Only scratch preferences changed. Normal data, Desktop beta,
  Android/WinUI references and the maximize fix remain untouched. No staging or commits.
