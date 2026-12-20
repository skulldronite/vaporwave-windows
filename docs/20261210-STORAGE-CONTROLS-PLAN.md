# Approved Storage and detail controls plan — 2026-12-10

The user approved implementation, including the clarifications below. No further approval needed.
Previous seven-change plan is complete (91 cases, 16 CTest processes).

- Settings: reclaim blank Library/Default player/About height without ragged columns. Storage gets
  the available extra height. Show app-data total, breakdown/donut, usage meter, disk-cache limit
  and Clear cache. Disk artwork defaults Unlimited; optional limits; RAM stays bounded.
  Clear regenerable artwork only, preserving music/custom images/playlists/settings/library data.
- Spotlight: Recently added/Most played/Recently played initially show 200, then add 200 at the
  bottom until all eligible tracks are available. Keep scroll position. Sort full eligible set
  before paging; play/shuffle use that full set. Retain natural ordering as default.
- Remove small repeated spotlight category labels.
- Spotlight and individual album/artist/genre: hero scrolls away; separate sort/action toolbar
  sticks below the app title bar. Sorting copies Tracks choices/direction; dice then outline-play
  icons at right. Remove hero Play/Shuffle buttons. Retain artist album sections and natural
  album disc headings; explicit album sorts omit interleaved disc headings.
- Replace shared dice artwork with a projected 3D cube, changing pips/orientation on activation.
  Existing labelled buttons elsewhere keep their words. Player-bar shuffle symbol unchanged.

Implementation and verification are complete. New StoragePageTests suite covers unlimited/
limited disk policy, preservation/clear generations, memory in-flight clear, balanced settings,
three spotlight pagination paths, six sticky toolbars, sorting/discs and single-fire dice motion.
No source edits during a build. Build only powershell -ExecutionPolicy Bypass -File build.ps1,
Release /W4 /WX. One rebuild per batch, status first. Full CTest and isolated visual checks.
Preserve staged/unstaged/untracked work. No staging, commits, push/pull, bypasses or lint/QC.
No sub-agents. Never kill user's app; ask to close if needed. Reference projects read-only.
Scratch: C:\Users\Umbra\AppData\Local\Temp\claude\s\330048070835\scratchpad.

## Completed verification

- Release build.ps1 passed /W4 /WX after compiler corrections. No application/test source edits
  followed the start of the successful build. Full CTest passed 17/17 processes in 21.11 seconds:
  97 named cases / 0 failures (77 core, 20 UI), including all six storage-pages cases.
- Isolated visible app used 521 generated tracks, separate app data, no registry integration and
  muted playback. Checked compact Settings at normal/full width, balanced columns, Storage total,
  donut/meter/Unlimited menu, and light/dark appearance. Clear-cache behavior and preservation were
  exercised by the native isolated regression, rather than deleting via desktop automation.
- Recently added hero scrolls away while toolbar stays pinned; old hero actions and repeated
  category label are absent. Loaded 200, then 400, then the remaining 121 without resetting scroll.
  All three spotlight paths and all six sticky detail paths pass regression checks.
- Album default disc headings and pinned controls checked visually; explicit sorting/disc behavior
  and artist section preservation covered by regression. Shared die visibly changes orientation/
  pips during its roll and starts shuffled playback. Player-bar shuffle glyph stays unchanged.
- Own test app closed gracefully. No commits, staging/index changes, push/pull, lint/QC gates,
  sub-agents or reminder changes. Earlier unrelated user visual verdicts remain unknown.

Evidence: scratchpad/storage-controls-20261210/release-build.log and ctest-final-97-passed.log.

Follow-up: shared sort toolbar now fills Pal().container, the same gray as the page, rather than
Pal().surface (black in OLED mode). Release build.ps1 passed; existing UI suites passed3/3,
20 cases /0 failures in17.96 seconds. No additional desktop visual check for this one-line fix.

## Authorized category and visibility follow-up — complete

The user requested separate Albums/Artists/Genres/Playlists storage amounts and clear buttons,
global track artwork clearable only through Clear all, a centered default-art preview, and a larger
die with clearer dots. Implementation, Release build, full CTest and isolated visual checks passed.

Page ownership is tracked beside the existing shared disk entries, without duplicate image keys
or pixel files. Shared group bytes are apportioned once across owners. The chart shows the four
group caches; global artwork remains in total usage and is protected from selective clears.
Clearing one category removes its ownership and deletes only entries no longer used elsewhere.
Existing unclassified entries conservatively retain global ownership. Their group usage is recorded
as it is requested. Shared bytes are apportioned once across owners; the global share stays out of
the chart. Music/library data remain preserved.
Four selective clear buttons accompany Clear all; the default limit remains Unlimited.

The preview row flexes and centers vertically in remaining tile space with extra margins. Shared
die size increases25->34 and pip radius0.14->0.23, with contrasting faces/dots in light and dark.
Player-bar shuffle remains unchanged. Added selective-clear preservation/generation/accounting
regression and preview/control assertions; final total98 cases,17 CTest processes.

The initial build/full tests passed, but visual inspection exposed missing category attribution
when album memory dedup reused a different track's disk entry. Bounded memory-key aliases now
follow the actual file stored by the worker, including replacement decodes after dropped jobs.
Selective clears retire alias ownership so later global requests cannot resurrect a cleared group.
New regression assertions cover this case without creating duplicate pixel files.

Final build.ps1 Release /W4 /WX passed. Full CTest passed17/17 processes,98 cases /0 failures in
20.65 seconds. No application/test source edits followed the start of this successful rebuild.
Isolated OLED UI confirmed all four nonzero chart segments after visits to the four group pages,
four clear buttons plus Clear all, balanced columns and centered preview. Enlarged high-contrast
die checked visually; animation single-fire and selective clear behavior covered by native tests.
No desktop deletion action was needed. Own test app closed gracefully; no commits/index changes,
lint/QC gates, sub-agents or automation changes. User's production app/data were left alone.
Evidence under scratchpad/storage-controls-20261210: storage-categories-corrected-build.log and
storage-categories-final-tests.log. Isolated app data: scratchpad/storage-categories-20261211.

## Second die redesign — complete

The user disliked the large-dot cube and requested a new design. The shared renderer now uses a
rounded ivory body, curved bevels/corner caps, soft cool shading, navy dots and one readable face.
Size34 remains; dots are better spaced and reduced to radius0.16. The full body rotates with a
small bounce; the existing540ms single-fire shuffle behavior and player-bar glyph stay unchanged.
Release build.ps1 /W4 /WX passed. Existing UI suites passed3/3 processes,21 cases /0 failures in
14.84 seconds. No source edits followed build start. Isolated visual checks covered labeled and
icon-only OLED buttons, rolling and shuffle playback, plus the labeled light-theme button.
Own app closed gracefully; no commits/staging/QC. User's aesthetic verdict remains unknown.
Evidence: scratchpad/storage-controls-20261210/rounded-dice-build.log and rounded-dice-tests.log.


## Card-pack replacement — implemented, verification pending

The user rejected the die and authorized a shuffled pack of cards. Replace every shared die
with four rounded ivory cards with blue patterned backs, split and stagger their return to
interleave them, then invoke shuffle once after700ms. Preserve the player-bar shuffle glyph.
Native card vectors replace the dice renderer and random face state. Rename the existing
single-fire regression; no new test count. Release build and isolated UI checks are pending
closure of the user's app. No source changes during the build; no commits/staging/QC.

### Card-pack replacement verification — complete

Corrective build.ps1 Release /W4 /WX passed. The initial build produced the new app but failed
compiling tests because a broad rename also changed indices calls; those calls were restored
before the successful rebuild. No source edits occurred during either build. Existing UI suites
passed3/3 processes,21 cases /0 failures in14.79s, including card-shuffle-invokes-once.
The app renderer uses a700ms split, staggered interleave and settle before the shuffle callback.
Isolated visual checks covered labeled/icon-only OLED buttons, labeled light-theme button,
mid-animation packet separation and shuffled playback. They used the new executable from the
initial build; only test calls changed for the corrective rebuild. Own app closed gracefully.
Evidence:scratchpad/storage-controls-20261210/card-shuffle-corrected-build.log and
card-shuffle-tests.log. No commits/staging/QC. User's aesthetic verdict is pending.
The user explicitly authorized graceful closure of their Vaporwave window for future builds.

## Random card suits — implemented, verification pending

User likes the card deck and requests randomly varied suits on the prominent card. Select one
of hearts, diamonds, clubs and spades uniformly at each activation; preserve it through the
animation. Keep the approved deck styling and timing. Added native suit shapes; original
diamond remains unchanged. Release build, existing UI tests and visual checks pending.


### Random suit verification — complete

Release build.ps1 /W4 /WX passed. Existing UI suites3/3 processes,21 cases /0 failures,15.07s.
No source edits during build. Repeated Shuffle clicks in isolated light-theme app showed varied
center suits, stable symbols during animation, preserved deck styling and shuffled playback.
Own app closed gracefully. Evidence:card-suits-build.log and card-suits-tests.log under the
existing scratchpad/storage-controls-20261210 directory. No commits/staging/QC.


## Animated front-card suit reveal — complete

User clarified the always-visible front card should change, with an animated transition instead
of the symbol swapping instantly on click. Current/pending suits now remain separate. A middle
card crosses over the front, hides the midpoint symbol change, then uncovers the new suit.
The new suit commits at completion. Original deck styling,700ms duration and single-fire remain.
Release build.ps1 /W4 /WX passed; existing UI suites3/3 processes,21 cases /0 failures,15.02s.
No source edits during build. Isolated light-theme labeled and compact buttons checked through
initial, crossing and settled frames; shuffled playback followed. Own app closed gracefully.
Evidence:card-suit-reveal-build.log and card-suit-reveal-tests.log in the existing scratchpad
storage-controls-20261210 directory. No commits/staging/QC. User aesthetic verdict pending.


## Fast deal-to-top animation — complete

User authorized a faster alternative: a middle card emerges and lands on top as the new front.
Replaced700ms covering/return motion with350ms single deal. Pending random suit travels on the
new card from behind the old front; old front settles beneath. Resting deck remains unchanged.
Release build.ps1 /W4 /WX passed. Existing UI suites3/3 processes,21 cases /0 failures,14.87s.
No source edits during build. Isolated light-theme labeled and compact buttons checked at
initial, extracted and landed frames; shuffled playback followed. Own app closed gracefully.
Evidence:card-deal-build.log and card-deal-tests.log in existing scratchpad/storage-controls-20261210.
No commits/staging/QC. User aesthetic verdict pending.

