# Search filtering and shuffle card edges

Approved 2026-12-16. Implementation complete. Release build and automated verification passed.

- Fixed neutral outer edges for light (charcoal) and dark (soft white) shuffle cards.
  Accent symbols and the inner decorative border remain unchanged.
- Native caret position is immediate. No independent caret movement or deletion wipe.
  Single appended glyphs retain a very short trailing-edge reveal; paste, replacement,
  selection, IME and deletion use immediate native ink.
- Search-only keyed reconciliation retains matching visible row identities, animates
  their positions, fades departing rows upward and introduces new rows upward.
  Departures have no input or accessibility presence. Fast reversals reuse visible
  departing rows, rather than queueing old searches. Other lists keep their existing path.
- Persistent empty-result body animates upward after the last matches depart, with
  a progressively drawn magnifier. Correcting a query reverses the transition.
- New filtering regression covers immediate data changes, track identity, intermediate
  motion, rapid reversal, empty-state entry/exit and retirement. Existing search sort
  coverage follows the new body container.

Standard build.ps1 Release build passed. Full CTest passed 23/23 suites, 143 cases,
zero failures, in 26.46 seconds. Logs: build/scratchpad/search-filter-20261216/.
The new regression exercises real Direct2D rendering and identity-based transitions.

Post-interruption native verification was limited: the scratch instance initialized its
GPU window, scanned six fixture tracks and remained responsive, but desktop automation
returned no windows after recovery attempts. No live visual acceptance claim is made.
Hidden scratch PID7856 was stopped; visible scratch PID6808 closed normally using its
main-window close request. No normal preferences, reference/Desktop/Android files,
staging, commits or lint/QC changes. Preserve maximize fix.
Executable: build/release/Vaporwave.exe.

Desktop retry: reset the node kernel and reinitialized Sky, launched scratch PID6528.
App reported a GPU window, six fixture tracks and responsive main window. Fresh Sky
inventory and alternate CUA inventory both returned no targetable windows. Live visual
verification remains blocked by desktop connection. Closed only scratch PID6528 normally.
No source or build changes during this retry.

Follow-up: desktop access recovered through the supported `sky.launch_app` path. Live
search entry, filtering, empty-state and returning-results checks now completed. See
20261216-DESKTOP-CONNECTION-RECOVERY.md for details and temporal inspection limits.
