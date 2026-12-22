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
- Drag the scroll bar itself with a finger (the thin strip at the right edge, or the
  thumb) on every list: Tracks, Albums, Artists, Genres, Playlists, Recently Added,
  Most / Recently Played, and the queue. The list follows the finger one-to-one.
- Tapping an editable field (the search box, the Transformer trim fields) requests
  the Windows touch keyboard. Windows may suppress it when a hardware keyboard is
  attached.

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
| LT / RT | Volume down / up while held (pull harder to go faster) |
| Menu / Start | Expand or collapse Now Playing outside dialogs |
| View / Select | Pause or resume from anywhere, including inside dialogs |
| L3 (press left stick) | Jump To: pick a letter to move through a long list |
| R3 (press right stick) | Mute / unmute |
| Right stick up/down | Scroll the focused panel; speed follows how far you push |

Holding a direction speeds up the longer it is held. Every button above can be
changed: Settings, Shortcuts, then the Controller view and its Customize button. That
card switches to the controller layout by itself when a controller is connected.
Choosing a button for a command swaps it with the command that had it. The D-pad and
left stick cannot be reassigned.

For a horizontal slider, use up/down to leave it; for a vertical EQ slider,
use left/right. A on a text field opens a basic controller keyboard. B cancels
that keyboard without discarding its parent editor. On a Transformer trim field, A
opens a time editor with nudge buttons and a number pad instead. In the search box,
Left and Right leave the field once the cursor is at the start or end of the text.
On a queue reorder grip,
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
7. In Now Playing, move around with the D-pad: every button (close, panel, Track Info,
   Queue, FX Studio) must be reachable and focus must never leave the player.
8. In Track Info, press Down from Size / Lyrics: Copy, then Explorer, then the path.
9. In Settings, the Shortcuts Customize button must be reachable with the D-pad.

Automated gesture and navigation tests accompany this build. Physical touchscreen
and controller behavior still needs confirmation on your devices.
