# Track press brightness and animation verification

User requested live typing/current-track transition checks and a dimmer held-press
highlight specifically for track rows.

In Cards.cpp, TrackRow now passes 60% of its existing press amount to the shared
DrawPressFeedback helper. The ordinary held layer therefore falls from 10% neutral
opacity to 6%. Hover, current-track background/title transition, press easing and other
widgets are unchanged. High-contrast press strength remains unchanged.

Backup and build/test logs: build/scratchpad/track-press-20261216/.
Standard build.ps1 Release build passed. Full CTest passed 23/23 suites in 29.38 seconds.
No application source changes were made after the successful build.

Live desktop checks used sky.launch_app and the user's library. Single-character append,
rapid multi-character entry and ordinary Backspace kept stationary text and adjacent caret
placement. Results heading followed the query. Switching from 2:22 to 1 Thing and then
1 Thing (featuring Eve) captured intermediate row/title colours and settled endpoints:
the previous row returned to neutral while the new row adopted the accent. A short drag
within the row exercised press/release feedback. The API does not offer an indefinite
mouse-down capture; the exact held opacity reduction is established by the paint change.
Existing rendered tests additionally check intermediate title/background pixels, same-track
rebind, reversal and recycled-row initialization.

Screenshot sampling is not a high-frame-rate recording and does not establish every-frame
smoothness or held-key repeat behavior. Ctrl+Backspace also exposed a separate native-edit
word-delete limitation: a stray character was inserted. This was reported, cleared and
left outside the scoped press change. Ordinary Backspace worked.

Cleared the test query, restored original track 2:22 and left playback paused. Card/theme
settings were unchanged. No reference packages, staged changes or commits were modified.
