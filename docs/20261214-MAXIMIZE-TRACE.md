# Maximize blink investigation, 2026-12-14

User sequence: window briefly disappears, returns at original size/position, then normal
Windows maximize animation plays. This differs from a blank maximized layout.

Added opt-in VW_WINDOW_TRACE=1 diagnostics only. No rendering behavior workaround applied.
WindowTrace.h records selected messages and a 1.5-second interval after a nonclient press or
system command; Gfx resize/Present and Window render record entry/exit in that interval.
Normal launches do not enable the trace. No user-library content is logged by this trace.

Standard Release build passed. Focused ui.regression passed: 9 cases, zero failures, 1.44s.
Isolated scratch-data GPU instance PID4668, Settings, 1280x800 ->1600x860 client size.
Captured two direct maximize clicks, two restores and native title-bar double-click maximize.

First direct maximize:
- WM_SYSCOMMAND SC_MAXIMIZE at119536976.966ms.
- WM_NCCALCSIZE TRUE at119536978.523, duration0.053ms.
- Default WM_NCPAINT at119536979.125, duration0.249ms.
- ResizeBuffers scope119536991.687..119536993.352, duration1.665ms.
- Present119537006.342..119537006.624.
- Whole system-command handler30.348ms.

Repeated direct maximize:
- SC_MAXIMIZE119596259.122.
- Default WM_NCPAINT119596261.259..119596261.505.
- ResizeBuffers119596266.078..119596267.150.
- Present119596274.346..119596274.729.
- Whole system-command handler16.524ms.

Native title-bar double-click maximize takes the same resize route; command12.094ms,
ResizeBuffers0.707ms. Restores17.084/16.579ms. No WM_SHOWWINDOW hide, iconic transition,
second maximize/restore command, or device recovery in the maximize interval. Window visible
flag stays1 throughout. No false-form WM_NCCALCSIZE in these captures. Native frame painting
is fast, so no evidence of a prolonged title-bar processing stall.

Conclusion and limit:
The app does not hide/reopen or spend half a second rebuilding its layout. There is an
in-place swap-chain replacement interval: old buffers are released/ResizeBuffers completes,
then scene painting takes another7..13ms before Present is submitted. The HWND uses
WS_EX_NOREDIRECTIONBITMAP, so there is no GDI redirection fallback. This is the leading
suspect for a transient empty composition at Windows animation handoff. It is not a proven
DWM output-frame diagnosis: UIA visibility and Present timing do not prove which pixels DWM
showed, and the window captures obtained here do not establish the reported disappearance.
Do not describe this as conclusively solved or fixed.

Next discriminating experiment: retain the old composition content until a separately
prepared replacement frame is ready, then switch contents, preserving normal OS animation.
Compare the resulting animation on screen with the baseline. Avoid disabling animations or
introducing a hide/show cycle. This is a proposed experiment, not implemented in this batch.

Raw log: build/scratchpad/maximize-trace-20261214/data/vaporwave.log.
Build/test logs in the same scratchpad directory. Isolated instance closed after capture.
Desktop Vaporwave-Windows-beta remains the prior verified build, unchanged.
No staging, commits, lint/QC, reference edits or agents.

Follow-up, 2026-12-14:
The separately prepared chain/retained old frame experiment was implemented, built and passed
regression tests. User confirmed that the visible pre-maximize disappearance persists.
Do not report this experiment as a blink fix.

Desktop recording reproduced it independently. Scratch DXGI duplication recorder (capture only,
no window input) saved 586 frames over 20 seconds. At frame 414, 14.131 seconds, the window
underneath Vaporwave is visible; at frame 415, 14.208 seconds, Vaporwave is present and scaling
through the normal maximize animation. This is output-frame evidence of the actual symptom,
not merely HWND visibility metadata. Artifacts: player-polish-20261214/dxgi.avi, dxgi.csv and
dxgi-contact.jpg under build/scratchpad. A slower GDI capture missed this frame and had a
212 ms capture gap, so it must not be used to conclude that the bug is absent.

Next comparison, build pending: retain the normal HWND redirection backing surface underneath
the existing DirectComposition UI instead of WS_EX_NOREDIRECTIONBITMAP. Opt-in diagnostic
VW_WINDOW_TRACE=1 plus VW_WINDOW_LEGACY_SURFACE=1 reproduces the former style in the same
binary for A/B recording. No animation suppression, hide/show, or production preference added.
The retained swap-chain handoff remains intact while testing this independent DWM hypothesis.

Backing-surface comparison REJECTED: standard Release build and full CTest23/23 passed, but
DXGI capture backing-maximize frame438/14.952s again shows the underlying window, then frame439
returns Vaporwave and animates. Removing WS_EX_NOREDIRECTIONBITMAP did not solve the symptom.
That change and its diagnostic switch were reverted; original extended style is restored.

Stronger isolation in the same binary/window: the existing gallery Cover grid page has no
native edit host and maximizes without the missing frame (gallery-maximize recording).
Restore, switch to existing Controls page, introducing its native TextInput helper, maximize:
missing window reproduced at frame426/14.612s, return427/14.673s. App content, audio and the
main Shell are therefore not required. This implicates the fully transparent owned popup used
as the native text-input host, rather than the swap-chain resize itself.

Current fix under build: make the transparent native edit host a WS_CHILD of the main window,
using parent-client placement coordinates. Text/selection still render through paintInk(),
unchanged. It no longer participates as an owned top-level popup in DWM window animations.
Trace-only VW_WINDOW_LEGACY_EDIT_HOST=1 (with VW_WINDOW_TRACE=1) restores the old popup for
same-binary A/B captures. Field regression checks no top-level edit host is created, while
existing glyph focus equality, native ink and scrolling/clip tests remain active.
Do not claim the fix verified until the new main-app capture succeeds.

Follow-up after child-host build: the layered child host was NOT a complete fix.
DXGI child-maximize-2 frame511 at16.738s shows an opaque black old-size frame before the
maximize animation. This differs from the underlying-window hole, but is still a visible defect.
Full CTest also rejected the layered child on the test executable's compatibility context:
ui.fields had three failures after edit-host CreateWindowEx failed. No success claim.

Next revision under build: keep WS_CHILD, remove WS_EX_LAYERED and give the host an empty
window region. The native edit remains logically visible for WM_PRINTCLIENT and keyboard
editing, but neither a top-level popup nor a layered child surface is presented by DWM.
Parent-client placement remains. Legacy trace-only popup comparison remains available.
The standard Release rebuild is region-host-build.log. Verification pending.

2026-12-15: repeated checks rejected the empty-region child as a complete fix too.
Two initial region-host captures were clean, but region-repeat frame270/9.602s shows a black
old-size backing frame on the first maximize; remaining three maximize attempts were clean.
Old owned-popup control in the SAME binary reproduced the underlying-window hole twice in
four attempts: legacy-repeat frames573/20.554s and1309/47.423s. One-off clean captures cannot
establish a fix. No claim of success.

Next isolated change: retain the proven transparent popup/native EDIT behavior, but make its
host unowned, rather than owned by or parented into the DirectComposition main window.
This keeps both its top-level grouping and its child HWNDs outside the main window's DWM
animation snapshot. Native focus, screen placement and paintInk remain the existing paths.
LegacyEditHost restores the old owner for the same-binary control. Field regression checks
that no edit host is owned. Standard Release rebuild unowned-host-build.log pending.
Region-host Release had passed all23 CTest processes,135 cases/0failures,26.82s.

User observation during unowned-host build: they reopened Vaporwave (the completed region-host
binary) and could no longer see the maximize defect. Work paused when asked. Explained that
our repeated region-host recording had one black frame in four attempts. User then authorized
letting the latest build finish, comparison and autonomous verification with a completion beep.
Saved the completed region-host executable and runtime assets before the new link to
build/scratchpad/player-polish-20261214/region-reference. Executable SHA256:
364DCD8D70A6F5398DBF042D3D8E4A8A5B516CCF92DCAE88B1261874910CFFF4.
For final repeated captures, avoid taking a separate WGC window screenshot during the maximize
animation itself. Use desktop DXGI recording plus text-only UIA refresh; a capture interaction
could confound a one-frame black result. This is a check on the measurement, not a proven cause.

Unowned-host standard Release completed successfully. Full CTest passed23/23 processes,
135 cases/0failures,30.95s. Logs unowned-host-build.log and unowned-host-tests.log.
Native desktop checks still pending; do not claim maximize fixed based on tests alone.

Unowned revision rejected by direct DXGI capture: unowned-direct frame270/9.221s exposes
underlying Codex before the first maximize animation. Other three maximize attempts do not
show the hole. All native window screenshots for this capture were delayed one second after
input, so this did not require a concurrent window screenshot. Its source is not selected.
Earlier unowned-repeat accessibility-click recording had no actual resize transitions and is
invalid as evidence. Direct coordinate clicks with the correct main screenshot fixed the test.
Saved region-reference comparison is now running with the identical direct-click method.

Final selection, 2026-12-15:
Kept the nonlayered empty-region WS_CHILD edit host and parent-client placement, together
with retained old-frame swapchain handoff. Restored only the three files changed by the
rejected unowned-popup experiment: TextInputNative.cpp, TextInputPlacement.cpp, FieldTests.cpp.
Unowned source copies and executable are retained in the local scratchpad for diagnosis.
The main HWND retains WS_EX_NOREDIRECTIONBITMAP and the normal Windows maximize animation.

Fair repeated desktop comparison (DXGI, window screenshots delayed until after transitions):
- region-direct: four maximizes at 9.521s, 27.175s, 45.520s, 64.718s were visually clean.
  Reviewed transition sheets 0, 2, 4 and 6. No disappearing or black old frame in these four.
- unowned-direct: first maximize still exposed the underlying window at frame270/9.221s.
The selected revision matches the one the user reopened and reported working. Earlier
region-repeat had one black frame in four with concurrent window capture; this remains a
caveat, not proof that capture caused it. Do not promise universal elimination or Windows 11
verification. No further speculative production change after selecting the better revision.

Native final checks on the selected saved executable: typed Beta and found one result;
Ctrl+A/replaced with Alpha and found one result; pasted #7B9C8A into the settings hex field,
observed accent update, then scrolled with the text remaining inside its field. Closed the
isolated test window cleanly. Only scratch preferences changed; normal user data untouched.

Restored build/release/Vaporwave.exe from region-reference, verified SHA256 exactly:
364DCD8D70A6F5398DBF042D3D8E4A8A5B516CCF92DCAE88B1261874910CFFF4.
This is the original standard Release build with full 23/23 CTest, 135 cases/0 failures,
26.82s in region-host-tests.log. Restoration did not run another build. Intermediate libraries,
objects and test executables may still be from the rejected unowned build; a future standard
build.ps1 invocation will rebuild the changed sources. Do not treat those intermediate tests
as revalidation of the restored selected executable. Both prior full suites passed.
