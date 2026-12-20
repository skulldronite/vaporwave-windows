# Network deletion confirmation

Network tracks now use explicit permanent deletion. The confirmation title is **Permanently delete track?**, its action is **Delete permanently**, and Cancel receives initial focus. The warning explains that neither Vaporwave nor the Windows Recycle Bin can restore the deleted file. The file, library, queue and playlist removals happen only after confirmation and successful file deletion. Existing decoder-release and playback restoration on failure remain in place.

Local tracks still use the Windows Recycle Bin. Its callback refuses permanent-delete fallback. The network deletion helper refuses local paths and directories, opens the selected entry without following a reparse target, and applies deletion through that handle. It creates no staging copy or recovery record.

The old network backup creation path was removed. Existing recovery records, backups, restore logic and Settings > Track recovery remain available. Their descriptions now identify these as copies saved by earlier versions. The updater does not migrate, delete or rewrite those copies.

Optimized x64 Release build passed (`build/20261217-permanent-network-build.log`). The normal CTest run passed23/24 suites, including all18 field cases. The same unrelated audio seek-target assertion seen previously failed once and passed its targeted rerun (`build/20261217-permanent-network-audio-recheck.log`). A native generated-file test on the Nebula SMB share verified permanent deletion, locked-file/directory refusal, local-path refusal, neighbour preservation, missing-file failure and absence of new recovery records. It removed only its generated fixtures and empty test folder (`build/20261217-permanent-network-smb-test.log`). Legacy restoration tests cover persisted records, exact bytes, overwrite refusal, unavailable destinations and retry. No user audio was deleted.

Live final-build verification confirmed the network warning, action label and preserved bottom padding. Cancel was used. The latest application remains open.
