# 2026-12-17 editor, lyrics and Now Playing polish

Status: implementation complete, optimized x64 Release build passed and all 24 CTest suites passed.
Checkpoint before this batch: bf2ccff.

## Changes

- Pointer selection no longer scroll-reveals an entire oversized embedded-lyrics block. Keyboard reveal remains available.
- Track Information stays alive under the editor and refreshes in place after save.
- Nested editor, cropper and discard cards share the existing modal backdrop. Closing cards retain their original stacking order.
- Pointer-opened modal cards no longer force keyboard-visible focus. Nested modals block input to underlying cards.
- Editor Save is a header icon with a saving animation; redundant footer buttons removed. Status is beside technical information, and the scrollbar has eight additional layout units of clearance.
- Editor background clicks release text focus.
- Track and disc input filters accept digits. Date entry accepts numeric ISO date prefixes and inserts separators during sequential typing; final calendar validation remains in the backend. Pasted invalid replacements are rejected as a whole, preserving existing text.
- Artwork cropper supports 90-degree clockwise and 180-degree rotation of actual decoded pixels, preserving zoom and re-clamping crop offsets.
- Copy Path uses local animated checkmark feedback.
- Queue count uses singular/plural grammar and animates count changes. Compact Lyrics/Back to queue link measures and animates its width with centered content.
- Queue header combines count, contextual link and compact clear action, with a narrow layout fallback.
- Clear upcoming uses keyed visible-row departures and a small stagger, preserving unchanged row identity and scroll position where possible.
- The bottom lyrics shortcut closes the side panel when lyrics are already open.
- Native C++ four-bar decorative FX button, independently authored from behavioral observations. Playback motion uses offset cycles, a 1.12-second pause/standby transition and a 1.92-second speed transition. It does not read or alter the audio spectrum visualizer.

## Verification scope

Regression coverage includes nested editor/save/discard, numeric/date replacement and undo, pointer lyric scrolling, destination width interpolation, count grammar and artwork pixel orientation. Existing backend format and audio-preservation tests retained.

Interactive checks use build/scratchpad/polish-20261217 with copied audio, generated embedded lyrics and isolated preferences. No Android files or reference builds are modified.

## Results

- Final build: build/20261217-polish-verified-build.log.
- Full test run: build/20261217-polish-verified-tests.log, 24/24 passed in 31.02 seconds.
- Live checks confirmed the compact queue header, four-bar FX rendering, pointer-opened information card without a focus ring, nested editor layout, blank-click defocus, date entry, save returning to and refreshing the same information card, cropper rotation and return without another backdrop tint.
- The first test run caught an overbroad focus-reveal guard. The final guard only suppresses pointer reveal for selectable text, preserving offscreen control reveal; both regression tests now pass.
- Added the existing Segoe MDL2 fallback to the animated copy icon for systems without Segoe Fluent Icons.
- A final relaunch was not returned by the desktop helper inventory, so the final lyrics check relies on the passing pointer-scroll regression rather than an additional live claim. Earlier interactive checks used the same implementation except for the narrowed focus guard and copy-icon font fallback.
