// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AccentRoles.h"

#include <algorithm>
#include <cmath>

namespace cr {

namespace {
// Keep a real artwork hue rich and readable; a colourless cover uses the theme hue.
constexpr float kVividSat = 0.5f;    // at least this rich
constexpr float kVividMinV = 0.72f;  // brightness range
constexpr float kVividMaxV = 0.98f;
constexpr float kInkContrast = 3.0f;    // a coloured icon / bar on its surface (graphics: 3:1)
constexpr float kFillVsSurface = 1.9f;  // fill must show against the surface
Color Vivid(float h, float s, float v) {
  return FromHsv(h, std::max(s, kVividSat), std::clamp(v * 1.08f + 0.02f, kVividMinV, kVividMaxV));
}

AccentRoles ColouredRoles(float h, float s, float v, Color surface, bool dark) {
  Color const vivid = Vivid(h, s, v);
  float fh = 0, fs = 0, fv = 0;
  ToHsv(vivid, fh, fs, fv);
  // fill: the vivid colour; only a light surface can make it vanish
  Color fill = vivid;
  float fillV = fv;
  while (fillV > 0.25f && ContrastRatio(fill, surface) < kFillVsSurface) {
    fillV -= 0.02f;
    fill = FromHsv(fh, fs, fillV);
  }
  // ink: the same colour, shifted only as far as the surface needs
  Color ink = vivid;
  float inkS = fs, inkV = fv;
  if (dark) {
    while (ContrastRatio(ink, surface) < kInkContrast && (inkV < 1.0f || inkS > 0.0f)) {
      inkV = std::min(1.0f, inkV + 0.02f);
      if (inkV >= 1.0f) inkS = std::max(0.0f, inkS - 0.03f);
      ink = FromHsv(fh, inkS, inkV);
    }
  } else {
    while (inkV > 0.1f && ContrastRatio(ink, surface) < kInkContrast) {
      inkV -= 0.02f;
      ink = FromHsv(fh, inkS, inkV);
    }
  }
  fill = ControlAccent(fill);
  return AccentRoles{.fill = fill, .ink = ink, .onFill = kOnFill};
}

}  // namespace

AccentRoles MixAccentRoles(const AccentRoles& a, const AccentRoles& b, float t) {
  return {.fill = Mix(a.fill, b.fill, t),
          .ink = Mix(a.ink, b.ink, t),
          .onFill = Mix(a.onFill, b.onFill, t)};
}

float ContrastRatio(Color a, Color b) {
  float const la = Luminance(a), lb = Luminance(b);
  return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
}

Color ReadableAccentInk(Color seed, Color surface, float target) {
  if (ContrastRatio(seed, surface) >= target) return seed;
  bool const lighten = Luminance(surface) < 0.18f;
  float h = 0, s = 0, v = 0;
  ToHsv(seed, h, s, v);
  Color end = FromHsv(h, s, lighten ? 1.0f : 0.0f);
  if (ContrastRatio(end, surface) < target) {
    seed = end;
    end = lighten ? Rgb(0xffffff) : Rgb(0x000000);
  }
  float low = 0, high = 1;
  for (int i = 0; i < 20; ++i) {
    float const mid = (low + high) / 2;
    if (ContrastRatio(Mix(seed, end, mid), surface) >= target)
      high = mid;
    else
      low = mid;
  }
  return Mix(seed, end, high);
}

Color NavigationInk(const Palette& palette) {
  if (palette.highContrast) return palette.onPrimary;
  Color const surface = Mix(palette.bg, palette.primary, palette.primarySoft.a);
  return ReadableAccentInk(palette.primary, surface, 7.0f);
}

AccentRoles DeriveAccentRoles(Color cover, Color surface, bool darkTheme, Color themeAccent) {
  float h = 0, s = 0, v = 0;
  ToHsv(cover, h, s, v);
  if (s < 0.2f) ToHsv(themeAccent, h, s, v);
  return ColouredRoles(h, s, v, surface, darkTheme);
}

AccentRoles AccentRolesFor(Color cover) {
  struct Memo {
    Color cover;
    uint32_t palette = 0;
    bool valid = false;
    AccentRoles roles{};
  };
  static Memo memo;  // UI thread only
  uint32_t const version = PaletteVersion();
  if (memo.valid && memo.palette == version && memo.cover.r == cover.r && memo.cover.g == cover.g &&
      memo.cover.b == cover.b)
    return memo.roles;
  memo = Memo{.cover = cover,
              .palette = version,
              .valid = true,
              .roles = DeriveAccentRoles(cover, Pal().surface, Pal().dark, Pal().primary)};
  return memo.roles;
}

}  // namespace cr
