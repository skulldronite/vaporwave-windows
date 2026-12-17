# Network track recovery

Historical implementation: new network deletions have since switched to permanent-delete confirmation. See [Network deletion confirmation](20261217-PERMANENT-NETWORK-DELETION.md). Existing recovery copies remain supported.

Status: implemented, built and verified on 2026-12-17.

The deletion confirmation now measures wrapped text at its actual card width. This preserves bottom padding for its action row instead of letting longer text push buttons onto the border. The shared modal-card measurement also covers the recovery dialog.

Local tracks continue to use Windows' Recycle Bin. UNC paths and mapped remote drives use a recoverable transfer:

1. Open the source with writes and competing deletes denied.
2. Copy to a unique folder under `%LOCALAPPDATA%\Vaporwave\track-recovery`.
3. Flush and compare the entire copy against the still-open original.
4. Persist the original path and recovery-copy location with a flushed, atomically replaced record. Mapped paths are resolved from the open file handle where supported.
5. Recycle the local copy through Windows Shell and record its real Recycle Bin path. If recycling is unavailable and the staged copy still exists, retain the local recovery folder instead.
6. Only after the recovery file and record exist, remove the original through its protected file handle. Library and playlist cleanup follows successful completion.

Settings has a **Track recovery** action in the tile containing file actions. It lists recovery records across app restarts and restores to their original locations. Restore copies and verifies the recovery file to a temporary file in the destination folder, then publishes it without replacement. Existing files, missing backups and unavailable destinations produce an error while preserving the backup. Restored copies in Windows' Recycle Bin remain there until the user empties it. The original library's playlist and favourite memberships are not reconstructed.

Recovery needs local disk space. Emptying Windows' Recycle Bin removes recycled recovery copies. If a transfer cannot finish, the source or its existing recovery copy is retained. The operation never falls back to deleting a network original without a verified recovery copy.

The Shell pre-delete callback refuses operations without `TSF_DELETE_RECYCLE_IF_POSSIBLE`. This matters when recycling is disabled or inaccessible: the network recovery flow keeps its staged copy, and ordinary local deletion reports failure with the original retained. Verification must run outside the restricted sandbox to exercise the actual Windows Recycle Bin; inside it the Shell reports that recycling is unavailable.

New regression coverage uses generated audio, not user tracks: real local recycling, byte-for-byte restoration, existing-name conflicts, locked sources, unavailable destination and retry, completed records, invalid recovery IDs, network-path routing, and deletion-dialog padding.

Live verification confirmed the network confirmation and its bottom spacing, the Settings action, and the empty recovery dialog. A separate native probe against a uniquely named temporary folder on the Nebula SMB share verified a real network deletion, a local Recycle Bin backup, refusal to overwrite a generated conflict, and byte-for-byte restoration to the original UNC path. The probe removed its own restored test file and empty network folder. No user audio was deleted.

The Shell callback used to obtain the recycled file is documented in [IFileOperationProgressSink::PostDeleteItem](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperationprogresssink-postdeleteitem). No new package dependency was added.

Final optimized x64 Release build passed (`build/20261217-network-recovery-verified-build.log`). The normal final test run passed 23 of 24 suites, including all 18 field cases; the unrelated `audio-engine/position-holds-seek-target` assertion failed once and passed on the targeted rerun (`build/20261217-network-recovery-audio-recheck.log`). Thus every suite passed across the final run and rerun. Earlier unrestricted whole-suite checks hit software-rendering timeouts in existing UI tests; the standard test environment passed those suites. The actual Recycle Bin operation was independently verified outside the sandbox, and SMB results are in `build/20261217-network-recovery-smb-test.log`.
