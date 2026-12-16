# Desktop connection recovery

Recovered native desktop access on 2026-12-16 using the computer-use skill's supported
`sky.launch_app` API. Shell-launched Vaporwave processes had responsive Windows handles
but were absent from the desktop tool's window inventory. The desktop-launched Release
application immediately appeared in inventory and supported screenshots, typing, clicking
and scrolling. Repeated operations continued to work.

This identifies a practical launch-context problem. The exact underlying Windows desktop
or isolation boundary has not been established. No allowlist, security settings or app
source changes were needed. Launch test applications through the desktop API for future
visual checks. Restarting Codex alone did not address the launch context.

Live checks covered search `2`, `22`, `223`, Backspace to `22`, empty-state entry and
returning-result intermediate frames. Caret placement remained adjacent in those checks.
Both shuffle card styles were inspected: black details on light cards, white details on
charcoal cards. Restored charcoal cards, cleared the test query and returned to Tracks.
Playback stayed paused on the original track. Scratch processes were closed.

The separate shell-based DXGI recording attempt failed with HRESULT 80070005. It produced
no usable recording and is not visual evidence. Desktop-tool screenshots work correctly;
these checks do not establish full high-frame-rate temporal quality or held-Backspace
behavior. Existing rendering tests provide the additional intermediate-frame checks.

No rebuild was necessary. The previously successful Release and 144-case test run remain
applicable because this recovery changed no application source.
