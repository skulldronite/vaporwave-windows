# Production visualizer


95. PRODUCTION VISUALIZER (2026-12-14, COMPLETE; SEE FINAL VERIFICATION BELOW)
Only Resonance (chosen Network original) and Alternative (unchanged Current) remain.
Resonance preview: flutter20,fullness35,rise15,fall115,blend25,width2.
Resonance expanded: flutter20,fullness40,rise20,fall110,blend25,width1.
Alternative both views: height100,variation1.50,rise30,fall110; original24/1024 maths.
Bars: canonical normal preview width /16 truncated,clamped16..256,then *.83*user multiplier,
nearest integer/clamped16..256. Userdefault1x. Expanded directly reuses preview count.
Both profile banks persist, preview/expanded values independent except shared per-profile Bars.
Settings Enable visualizer tuning defaults off; saved tuning applies even while hidden.
Animated shared sidebar Visualizer Tuner, profile dropdown, per-control factory resets,
confirmed selected-profile Reset to factory (both views+Bars), Restore previous session.
Buttons compare actual values continuously and disappear again when matching baseline.
Previous snapshot exists only after an edited session closes, never changes during autosave.
Expand/collapse preserves live levels and interpolates view settings including blend width.
Discarded comparison profiles/analyser infrastructure and obsolete tests removed; Network
production analyser verified by retained archived reference oracle test. No reference edits.
User restriction: DO NOT close their app. No process observed before this build.
Standard Release build and regression/native verification pending. No QC,lint,staging,commits,
push/pull,agents. CLAUDE irrelevant. Source/tests frozen once build starts.

The previous experiment profiles and temporary comparison controls are retired.
Resonance measures 256 ranges with the original 8192-sample Hann FFT and peak pooling.
Flutter filters small temporal changes; Fullness adds bounded visual body without moving
silence or clipping peaks. Neighbour blend lifts weak bars from original adjacent peaks,
without cascading or reducing strong notes. Width selects the shoulder radius (Off–8).
Rise and Fall are separate temporal envelopes, 0–250 ms. Alternative retains the original
24-range/1024 FFT analyser and eased interpolation, with Height, Variation, Rise and Fall.

Settings are autosaved through the existing user-data debounce and flushed on normal exit.
A separate previous-session snapshot updates only on clean closure after tuning was edited.
Factory reset affects the selected profile's preview, expanded and shared Bars only.
Previous-session restore affects that same profile only. Neither changes the stored snapshot.


COMPLETE: production visualizer Release build succeeded with /W4 /WX and optimized linking.
Final log visualizer-production-20261214-build-verified.log; full CTest23/23processes,
131cases/0failures,27.50s, visualizer-production-20261214-tests-verified.log.
Initial full run22/23failed only shared-bars test stale button label; rendering before the
next action fixed the test. Dedicated FX rerun5/5passed, then final full suitepassed.
No app-source changes after successful build; no lint/QC,commits,staging,agents or reference edits.
Native isolated scratch-data GPU checks passed at1280x800: tuning hidden by default, Settings
Enable visualizer tuning reveals icon; animated full-height sidebar, Resonance/Alternative
menu, Alternative100/1.50/30/110, Resonance specified defaults, shared47bars in both views,
equal tuner bounds. Preview Flutter20->21 autosaved with no previous snapshot; clean closure
created previous21. Restart retained enable/profile/value, previous reset hidden until edit.
21->20 hid factory and showed previous; restore returned21. Expanded kept20/40/20/110,
25blend,width1,47bars. Factory confirmation reset both views while snapshot remained intact.
Sky set_value first reported no top-level windows after applying21; fresh read verified21,
no blind retry. Initial sandbox test was invisible; approved PID712 termination via taskkill
(after Stop-Process internal null-reference), then visible elevated launch verified successfully.
User explicitly reinstated permission to close Vaporwave/instances when needed, permanently
for this workflow; earlier prohibition was one-time only. No pending permission/blocker.
Isolated test closed after verification. Scratch edits did not touch normal listening data.
