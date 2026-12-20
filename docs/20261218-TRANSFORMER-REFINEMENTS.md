# Transformer refinements

Audio protection testing controls and their persisted preferences are retired.
Old testing keys are ignored on load and dropped on save. Production defaults keep
Normal transparent except for the final real-over safety guard. Processed paths
retain peak protection before listening volume, and EQ retains auto headroom.
The legacy 90% soft curve is removed. The main FX Studio visualizer is unchanged.

Track Info remains in the modal stack when opening either child editor. Both child
cards cover its full dimensions, sharing the original backdrop. Returning reveals
the existing information card instead of recreating it.

Transformer reserves its expanded trim dimensions from the start. Right-button
horizontal dragging pans a zoomed waveform without seeking or moving boundaries.
A manually panned view stays put until another zoom operation; playback does not
immediately undo navigation. Disabling trimming uses the full source, while keeping
the most recent valid trim boundaries and loop preference for the editing session.

Header actions replace the bottom footer. Export cancellation is a compact header
button. Saved-copy reveal is a header folder icon. Play Copy appears beside
Original/Processed and becomes Last Copy after new edits. Saved-file playback uses
unity speed/pitch without applying protection again; preview volume remains local.
Export runs on an immutable options snapshot while preview transport stays usable.

Filenames use Slowed, Sped Up or Custom suffixes. Named presets retain their named
identity even when the user has customized the preset values. Other settings use
both speed and pitch relative to unity. Title metadata uses (Slowed), (Sped-up),
or (Custom). Trim alone adds a Trimmed filename suffix and preserves the title.
Unedited conversions preserve names and offer only FLAC/WAV, with equal blue actions.

The native save picker starts in the Windows Music known folder. The format prompt
remains in place behind it, including after cancellation. Its closing animation
starts only after a destination is accepted. Existing-file and source-overwrite
protection remain unchanged. Full-track processed audio protection is unchanged.

Release build passed. All 27 CTest suites passed, including the expanded metadata,
trim restoration, pan isolation, fixed sizing and retired-preference regressions.
The metadata checks caught and fixed a PropertyMap append that duplicated existing
MP3 titles. Tagged source files now verify the final title in FLAC, WAV and MP3.

Interactive checks confirmed retained Track Info beneath both editors, full child
coverage, unchanged dialog size during trim reveals, restored trim boundaries,
two blue lossless-only actions for unchanged audio, Music as the native picker
default, and retention of the format choice after native picker cancellation.
Right-button pan is covered by direct widget-event regression because the desktop
automation API supports only left-button drag injection.

The full Slowed 22 export completed while preview playback continued. Reading the
finished FLAC confirmed 12,040,488 frames at 44.1 kHz / 24-bit, duration 273.026939
seconds, title `22 (Slowed)`, artist Taylor Swift, no decoder error, and a sample
peak of 0.997257590. Preview volume was reduced to 10% during export; the saved
signal retained its expected level. The source SHA-256 is unchanged.

Manual verification also caught preview EOF preceding the MP3 metadata duration.
Transformer now consumes the actual transport EOF event and rewinds for replay,
including saved-copy playback, rather than waiting for the duration hint.
The final replay build passed core.audio-engine, core.export-audio, ui.appearance
and ui.fields. A two-second 22 copy verified saved-copy EOF rewind and replay.
Further edits correctly change Play Copy to Last Copy. Canceling the format choice
from the close-save flow restores Save Your Changes with the same backdrop.
