# Touchscreen and controller test build

Extract the ZIP before opening Vaporwave.exe. This is an optimized x64 Release build.
Use a local copy of **22** for playback checks. Please report your Windows version,
device/controller model, and the exact steps for any problem.

## Touch

- Tap controls and tracks normally. Swipe lists and Settings to scroll; releasing
  a swipe adds momentum. A swipe must not accidentally start a track.
- Hold a track briefly to open its context menu.
- Drag seek, volume, tempo, pitch, and EQ sliders directly.
- Pull the mini player upward to expand it; pull empty space in the full player
  downward to collapse it. Queue and lyrics scrolling should stay in their panel.
- Drag the queue's reorder grip to move a track; hold near an edge to scroll.
- In Transformer, tap the waveform to seek. When zoomed in, drag the waveform to
  pan, or drag a trim handle to change the selection.
- Tapping an editable field requests the Windows touch keyboard. Windows may
  suppress it when a hardware keyboard is attached.

## Controller

Use an Xbox/XInput-compatible controller. Other controllers require their usual
XInput compatibility layer; native PlayStation/DirectInput support is not included.

| Control | Action |
| --- | --- |
| D-pad / left stick | Move focus; adjust a focused slider along its axis |
| A | Activate the focused control |
| B | Back / dismiss the current app dialog |
| X | Play / pause; Transformer preview when its dialog is open |
| Y | Context menu for the focused track |
| LB / RB | Previous / next track outside dialogs |
| Menu / Start | Expand or collapse Now Playing outside dialogs |
| Right stick up/down | Scroll the focused panel |

For a horizontal slider, use up/down to leave it; for a vertical EQ slider,
use left/right. A on a text field opens a basic controller keyboard. B cancels
that keyboard without discarding its parent editor. On a queue reorder grip,
A enters Move mode, up/down moves the track, and B exits Move mode.

Controller input is active only while Vaporwave has focus. Holding a button while
switching back must not trigger it until it is released and pressed again.
Native Windows file pickers still use touch, mouse, or keyboard.

## Please check on the two devices

1. Scroll Tracks, Albums, Artists, Playlists, and Settings, including list boundaries.
2. Open context menus and dialogs; cancel them and check focus returns correctly.
3. Play 22, switch to Slowed, adjust volume and seek, then return to Normal.
4. Navigate tempo/pitch and EQ controls, including linked sliders and presets.
5. Reorder the queue and test Transformer panning, trimming, and preview controls.
6. Disconnect/reconnect the controller and switch to another app and back.

Automated gesture and navigation tests accompany this build. Physical touchscreen
and controller behavior still needs confirmation on your devices.
