# Neutral cards and track motion

Approved 2026-12-16. Implementation and automated verification complete.

- Card suits and inner decorative outlines are white on charcoal and black on light faces.
  Neutral outer edges, face gradients and deal motion remain unchanged. Updated Settings copy.
- Shared track hover surface opacity reduced from 6% to 5%, preserving hover and press timing.
- Playing-row background and title colour share a 240 ms retargetable transition. Number colour
  follows it too. Stable identities preserve motion across rebinds; recycled rows initialize
  directly. Moving rows bypass the resting cache, which is invalidated through the final frame.
- Search append reveal slowed from 55 to 110 ms, still starting 90% revealed. Native caret,
  deletion, paste and selection remain immediate. Results-title wipe now lasts 110 ms too.
- Updated deck colour tests and added rendering checks for title/background interpolation,
  same-track rebinding, fast reversal and recycled-row initialization.

Standard build.ps1 Release build passed. Full CTest passed 23/23 suites, 144 cases with
zero failures, in 26.90 seconds. Logs: build/scratchpad/neutral-cards-20261216/.
Rendering regressions confirm neutral deck invariance and playing background/title intermediate
frames, rebind continuity, rapid reversal and recycled-row initialization.

Scratch native PID10748 initialized its GPU window, scanned six fixture tracks and was responsive.
Fresh Sky and alternate CUA desktop inventories still returned zero windows after the user's
Codex restart. Live visual inspection remains blocked; no visual acceptance claim is made.
Closed the isolated instance normally. Preserved prior work, normal preferences,
Desktop/reference/Android builds and maximize fix. No staging/commits/lint/QC.
Executable: build/release/Vaporwave.exe.

Follow-up: desktop access recovered through `sky.launch_app`. Live light/charcoal deck
and search transition checks completed. See 20261216-DESKTOP-CONNECTION-RECOVERY.md for
the evidence, restored preferences and limits of screenshot-based animation inspection.
