# Contributing to Vaporwave

Thank you for helping. This page explains how contributions are licensed and what a change
must include before it can be merged.

## License of contributions

Vaporwave's original files are licensed under the [BSD 3-Clause License](LICENSE). By sending a
change, you agree that your contribution is licensed under the same license, and that you have
the right to submit it. Do not send code, artwork, fonts or text that you did not write or
that you are not allowed to license this way.

Every new first-party `.cpp` and `.h` file starts with these two lines:

```
// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
```

## Adding a third-party component

Before a new library, font, icon set or other outside file ships, add all of the following:

1. Its unmodified license or notice text under `assets/licenses` (or keep the upstream license
   file beside the vendored source in `third_party`).
2. A line in `app/app.rc` that embeds that text, and an entry in `app/ui/LicenseData.cpp`, so it
   appears in Settings > Licenses.
3. A copy step in `CMakeLists.txt`, so the notice is packaged in the `licenses` folder.
4. For components that require it (for example LGPL or MPL), the corresponding source and any
   instructions for replacing or rebuilding the component.

Vendored code in `third_party` is replaced only with approved upstream versions and is never
edited locally.
