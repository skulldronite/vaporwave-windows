# Ctrl+Backspace word deletion

The shared single-line EDIT control inserted DEL (U+007F) for Ctrl+Backspace.
TextInputNative.cpp now handles Ctrl+Backspace keydown: preserve an existing selection,
or use the control's native Ctrl+Left navigation to locate the preceding word boundary,
then replace the range with empty text using undo-enabled EM_REPLACESEL. The translated
DEL character is consumed. Native change notifications, caret rendering and input
presentation remain in place. Alt-modified keydown is not intercepted.

Added a native-field regression covering whole-word deletion, undo, partial-word deletion
at a middle caret, selection deletion, start-of-field and repeated deletion through
trailing whitespace. Test keyboard-state changes are thread-local and restored by RAII.

Build backup/logs: build/scratchpad/ctrl-backspace-20261216/.
Standard build.ps1 Release passed. Full CTest passed 23/23 suites in 31.37 seconds,
including the new native Ctrl+Backspace regression. No source changes after that build.

Live verification through the computer-use skill confirmed `devil eyes` becomes `devil `,
Ctrl+Z restores and selects `eyes`, Ctrl+Backspace removes the selection, and another
Ctrl+Backspace clears the remaining word/space. No stray character appeared. Cleared search,
returned to Tracks and left the original track paused. Normal settings were unchanged.
