# Appearance and live player polish, 17 December 2026

Status: complete. Optimized x64 Release built successfully. All 24 CTest suites passed in 37.97 seconds.

- All three accent choices share neutral gray surfaces. Factory fill colors are fixed, curated values. Custom colors retain adaptive contrast protection and stored hex values.
- Retire temporary saturation and brightness controls. Hue-generated colors use 80 percent saturation and the existing 85 percent value. The full-width hue strip now ends at pink (330 degrees), with thumb travel aligned to its gradient.
- Add space between each license heading and expanded body.
- Remove the Open Files shortcut action and default Ctrl+O binding. Legacy bindings for that action are ignored, while other custom bindings remain. File opening is still available in Settings.
- Apply consistent title capitalization to headings, short actions, sorting labels, menus and shortcut names.
- Both player FX icons use five broad measured frequency groups from the existing playback analyzer. The buttons share sampling and envelopes, settle when paused, retain their active tint and click behavior, and do not change the main visualizer mode. Optional network analysis expires when it has no active subscriber.
- Queue/Lyrics header position, count visibility, destination width and trash visibility transition together and reverse smoothly. The count uses its natural text height and is centered vertically with the destination pill. The lower Lyrics shortcut remains a toggle, with an active state and Close Lyrics tooltip.
- Touchscreen work is deferred. Existing visualizer profiles and tuning are preserved.

Validated with the optimized x64 release, all 24 CTest suites, and native UI checks using isolated preferences. Live checks covered neutral dark surfaces with OLED off, both factory accents, removal of calibration controls, five-bar playback and pause states, Queue/Lyrics transitions, the lower Lyrics toggle, count alignment, extension search, shortcut layout, and license expansion spacing. No Android code used and no new dependencies. Logs: build/20261217-final-polish-build4.log and build/20261217-final-polish-tests2.log.


