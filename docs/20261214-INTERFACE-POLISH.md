# Approved interface and licensing batch

Approved by the user on 2026-12-14. Implementation and Release verification are complete.

- Replace the Visualizer Tuner's text arrow with an animated vector chevron.
- Keep the last presented window surface through GPU waiting and layout during maximize/resize.
  Retain the redraw request if beginning a frame fails, and repaint after device recovery.
- Add the saved Visualizer gradients switch below Enable visualizer tuning, default on.
  Off uses the app accent with stable, subtle shades, for both profiles and both presentations.
  Spectrum analysis, tuning, response and timing stay unchanged.
- Use the user's exact preset-specific active/inactive moon and lightning tooltips.
- Keep three unique recent searches, newest first. Migrate old saved history, promote repeated
  queries, and unfold/retract the dropdown with clipping instead of fading.
- Resolve Queue's playing state and title colour live while it remains open, without rebinding
  rows or disturbing scrolling/dragging just to refresh a colour.
- Shorten Tracks hover entrance from 110 to 75 ms; retain the 110 ms exit and existing curve.
  Input already picks the latest target, so no global frame rate or cache changes are needed.
- Add an information "i" button left of Queue and lyrics in full Now Playing, opening the
  existing Track Details dialog. Disable it without a current track.
- License original source under standard BSD 3-Clause, credited to
  Vishan Karunaratne (skulldronite), 2026. Embed the root LICENSE in Settings > Licenses and
  copy it next to the built executable. Third-party licenses remain separate and unchanged.
- Display version 1.0.0 in Settings, Licenses and Windows executable version metadata.
  CMake project version and manifest already use 1.0.0.

Fonts are unchanged at the user's request. No Android, WinUI, Desktop or network reference
changes. No commits, staging, push/pull, lint/QC or agents. Closure of Vaporwave instances is
authorized as needed. Release builds use the standard build.ps1 invocation only.

Regression coverage includes saved history migration and eviction, saved gradient preference,
opaque spatial history reveal/close/reversal, live Queue colours, profile colour geometry,
exact tempo tooltips, and information/license controls in the existing UI suites.

## Final verification

Standard Release build passed with /W4 /WX and optimized linking. Full CTest passed:
134 cases, zero failures across 23 processes, 27.08 seconds.
Logs: build/scratchpad/interface-polish-20261214/build-resize-verified.log and
tests-resize-verified.log. The first compile needed float literals in the hover duration.

Native verification caught an old-size layout after moving buffer resize behind layout.
Window::clientSize now reads actual Win32 client dimensions instead of old buffer dimensions.
The existing rendering regression now checks growing and shrinking windows, requiring the
first resized frame's layout and buffer dimensions to match the client area.
The final isolated GPU instance filled both maximized and restored windows correctly;
no complete window blanking was observed. This was checked on this Windows 10 machine,
not on a separate Windows 11 machine.

Native checks also confirmed the vector profile chevron/menu, profile selection, gradient
switch placement and persisted off state, exact inactive tempo tooltips, three recent-search
rows and selection, the disabled information icon without a track, Settings version 1.0.0,
and the expanded Vaporwave license with full BSD clauses and correct author credit.
Automated pixel checks cover live Queue colour changes and solid clipped history transitions.
Windows executable metadata reports 1.0.0; the distributed LICENSE matches the root file.

The isolated instance used scratch preferences and was closed after verification. Normal
listening preferences were not edited. No source changes followed the final successful build.
All work remains uncommitted; staging, QC/lint and reference projects were untouched.
