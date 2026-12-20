# Theme-aware window icons

The original `assets/vaporwave.ico` remains unchanged and stays first in the executable's
icon resources. Explorer, desktop shortcuts, and existing pinned shortcuts retain that
default identity. The running window selects the light or dark resource after resolving
the app's appearance, including System mode, command-line overrides, and high contrast.
Both small and large native window icons are updated before the window is shown and on
theme changes. DPI changes reload the appropriate size from a per-UI-thread cache.
Cached handles are destroyed when that thread exits; repeated theme changes reuse them.

The light asset is `assets/vaporwave-light.png`, packaged into
`assets/vaporwave-light.ico` by `tools/build-light-icon.ps1`. Sizes are 16, 20, 24, 32,
40, 48, 64, 96, 128, and 256 pixels. The dark icon's SHA-256 is unchanged:
`6D36FE9C2F1D0D5AFDC06EBD345B36EEAB7702B3B2421F1D158EF3D528D0CF6D`.

Pinned/grouped taskbar buttons can use a shortcut icon instead of the running window's
icon. This implementation does not rewrite user shortcuts, change app identity, restart
Explorer, or promise dynamic refresh of those cached icons. Windows 11 behavior requires
separate verification on a Windows 11 system.

## Verification

- Optimized Release build succeeded; the guard verified `/O2` in all 393 C/C++ commands.
- `build.release-optimization`, `ui.regression`, and `ui.appearance` passed (3/3).
- The new native icon test checks small/large bitmap contents, dimensions, light startup,
  dark startup override, repeated theme changes, System mode, and cache reuse.
- Light/dark appearance was switched in the running Release app and restored to dark.
- Small-size artwork preview inspected at 16, 24, 32, and 48 pixels.
- Native window icon selection is covered by tests; pinned taskbar refresh and the
  Alt+Tab shell presentation were not visually verified. Existing pinned shortcut retained.
- No audio code or main FX Studio visualizer code changed in this batch.

## Final pinned-icon experiment

A separate optimized native probe under `build/scratchpad/pinned-icon-final` tested
`System.AppUserModel.RelaunchIconResource` with its own explicit AppUserModelID,
relaunch command, display name, and the two icon resources. Windows accepted the light
resource update (`S_OK`) and property readback matched, but the taskbar continued to
show the dark icon. Pinning the executable also created an additional entry separate
from the running probe, so this did not establish a safe migration for an existing pin.

The attempt to pin the running probe through its taskbar menu was inconclusive:
desktop automation returned `failed to activate captured window` for the menu action.
No reliable pinned refresh was demonstrated, and none of this experimental code was
integrated into Vaporwave. The temporary executable pin was removed, the probe closed,
and Explorer restored to its original release folder. The existing Vaporwave pin was
never selected or modified. The three shortcut files visible to the execution session
had identical before/after SHA-256 hashes; that session did not expose Vaporwave's pin
as a shortcut file, so its preservation was checked visually and by avoiding all actions
on it. No production audio or main FX Studio visualizer code was touched.

## Artwork provenance

Created with the built-in image-generation tool using a PNG rendering of the existing
dark icon as the edit target. The light version uses deeper magenta on neutral off-white,
with less glow for small-size contrast. The generated artwork is a visual variant rather
than a mathematically identical recoloring of the original silhouette.

Prompt:

> Edit this exact application icon to a light-mode palette. Preserve the exact musical note
> silhouette, proportions, location, generous margins, and square composition of the reference.
> Replace solid black background with uniform neutral off-white #F6F5F4. Replace bright pink
> neon note with a rich deep magenta #A61960 with subtly brighter magenta interior, crisp
> readable silhouette. Greatly reduce the luminous glow to a restrained very soft magenta
> edge shadow so it stays distinct on light background. No additional elements, no text,
> no border, no rounded-square container. This is a production Windows app icon, must
> read clearly at 16px and32px. Output square.
