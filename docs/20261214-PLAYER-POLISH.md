# Player polish and retained resize frame

Approved scope: retain the old frame through maximize preparation; diagnose subtle scrolling
text shifts; inset shared toolbar dividers; playlist detail sorting; shared heart animation;
control-centered tooltips; animated license sections; remove the Vaporwave icons notice.

Implemented:
- Resize prepares a separate composition chain and target. The existing visual stays attached
  until a complete replacement is rendered and presented successfully. No hide/show or changes
  to the native maximize animation. Superseded pending chains are released. Allocation failure
  retains the displayed chain and requests another frame. Present/commit failures retry.
- Tooltips use source control bounds, centered above with an 8 DIP gap and window edge clamps.
  Tempo main icons exclude their separate 14 DIP arrow targets. Resize dismisses stale tooltips.
- Shared toolbar divider has matching 20 DIP insets and reduced opacity.
- Playlist details use the same sticky toolbar and scrolling hero. Natural Playlist order,
  reverse and existing track sorts change the view only. Stable occurrence mapping preserves
  duplicate entries and missing source positions for removal. Existing code has no playlist
  drag-reorder UI to disable. Empty playlists keep their header/actions and disabled playback.
- Mini/full favourite hearts share a cached vector outline, animated fill, restrained pulse
  and six brief sparks; removal contracts to outline. Track changes do not celebrate favourites.
- License content uses clipped height reveal/retraction. The Vaporwave icons notice and its
  resource embedding are removed; Material icons license and all other notices remain.

Text shift diagnosis: smooth ScrollView offsets are fractional. DirectWrite uses default text
pixel snapping; RowCache separately snaps translated row surfaces to physical pixels. This can
produce tiny baseline/raster changes while moving. Exact live symptom is not reproduced yet.
No global scrolling/text raster change in this batch, because rounding smooth offsets or disabling
text snapping broadly can trade this symptom for stutter or blur. Deferred pending isolated proof.

Validation: standard Release build passed /W4 /WX and optimized linking. The first attempt
compiled the application but rejected an integer-to-float literal in a new test; corrected to
46.0f and repeated the standard build. Full CTest passed 23/23 processes, 135 cases, zero
failures. Logs: build/scratchpad/player-polish-20261214/build-retry.log and tests.log.
Native isolated GPU checks verified license reveal/retraction and notice removal, empty playlist
hero/actions/disabled sticky sorting toolbar, matching inset divider, maximize/restore layout.
Heart motion, duplicate playlist occurrence mapping and retained resize handoff have regression
coverage. Native loaded-playlist verification passed: natural Gamma/Alpha/Beta, reverse
Beta/Alpha/Gamma, Title ascending Alpha/Beta/Gamma; Play all starts the sorted first track.
Clean closure preserves the saved Gamma/Alpha/Beta playlist order. Mini favourite and full-player
unfavourite states and intermediate vector rendering checked. Tooltip placement is implemented
but full cursor-hover coverage remains unverified by the native input tool.

IMPORTANT: user tested this build and confirmed the old-frame experiment did NOT fix the blink.
A DXGI desktop recording then reproduced the disappearance: frame 414 at 14.131 seconds shows
the underlying window, frame 415 at 14.208 seconds shows Vaporwave again in its maximize
animation. The GDI recorder missed this frame and stalled during the transition. Recordings
are local scratch artifacts, not distributed application files. See MAXIMIZE-TRACE for next test.
Windows 11 verification requires that environment. No staging, commits, QC/lint, reference edits
or desktop-copy updates.

Final maximize selection, 2026-12-15: selected the nonlayered empty-region child edit host
(parent-client placement), plus retained old-frame presentation. This is the revision the
user reported working. A later unowned-popup experiment still exposed the underlying window
and was rejected. Source and build/release/Vaporwave.exe restored to the selected revision.
Its latest desktop DXGI recording showed four clean maximizes; earlier capture had one black
frame, so universal resolution is not claimed. Native search replacement, hex paste/accent
update and scrolling field clipping passed. Isolated test instance closed. Selected executable
already passed standard Release /W4 /WX and full 23 CTest processes, 135 cases, zero failures.
No extra rebuild after restoring the exact tested binary. Full artifacts and remaining
measurement caveat: docs/20261214-MAXIMIZE-TRACE.md. Minor scrolling text shift remains deferred.
