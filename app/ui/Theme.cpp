// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Theme.h"

#include <windows.h>

#include <algorithm>
#include <cmath>

namespace cr {

Color Rgb(uint32_t hex, float a) {
  return Color{.r = static_cast<float>((hex >> 16u) & 0xFFu) / 255.0f,
               .g = static_cast<float>((hex >> 8u) & 0xFFu) / 255.0f,
               .b = static_cast<float>(hex & 0xFFu) / 255.0f,
               .a = a};
}
Color WithAlpha(Color c, float a) {
  c.a = a;
  return c;
}
Color Mix(Color a, Color b, float t) {
  return Color{.r = a.r + (b.r - a.r) * t,
               .g = a.g + (b.g - a.g) * t,
               .b = a.b + (b.b - a.b) * t,
               .a = a.a + (b.a - a.a) * t};
}
Color FromHsv(float h, float s, float v) {
  h = std::fmod(h, 360.0f);
  if (h < 0) h += 360.0f;
  const float c = v * s, x = c * (1 - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1)), m = v - c;
  float r = 0, g = 0, b = 0;
  if (h < 60) {
    r = c;
    g = x;
  } else if (h < 120) {
    r = x;
    g = c;
  } else if (h < 180) {
    g = c;
    b = x;
  } else if (h < 240) {
    g = x;
    b = c;
  } else if (h < 300) {
    r = x;
    b = c;
  } else {
    r = c;
    b = x;
  }
  return Color{.r = r + m, .g = g + m, .b = b + m, .a = 1.0f};
}
void ToHsv(Color c, float& h, float& s, float& v) {
  const float mx = std::max({c.r, c.g, c.b}), mn = std::min({c.r, c.g, c.b}), d = mx - mn;
  v = mx;
  s = mx <= 0 ? 0 : d / mx;
  if (d <= 0)
    h = 0;
  else if (mx == c.r)
    h = 60.0f * std::fmod((c.g - c.b) / d, 6.0f);
  else if (mx == c.g)
    h = 60.0f * ((c.b - c.r) / d + 2.0f);
  else
    h = 60.0f * ((c.r - c.g) / d + 4.0f);
  if (h < 0) h += 360.0f;
}
float Luminance(Color c) {
  auto const lin = [](float v) {
    return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
  };
  return 0.2126f * lin(c.r) + 0.7152f * lin(c.g) + 0.0722f * lin(c.b);
}

namespace {

// Backgrounds, text and outlines are plain greys whatever the accent colour is: a white page stays
// white and the text stays neutral, only the accents carry colour.
void NeutralSurfaces(Palette& p, bool dark) {
  if (dark) {
    p.bg = Rgb(0x101010);
    p.surface = Rgb(0x161616);
    p.container = Rgb(0x1C1C1C);
    p.high = Rgb(0x242424);
    p.highest = Rgb(0x2D2D2D);
    p.text = Rgb(0xEDEDED);
    p.textDim = Rgb(0xB8B8B8);
    p.outline = Rgb(0x7E7E7E);
    p.outlineVar = Rgb(0x3A3A3A);
  } else {
    p.bg = Rgb(0xFCFCFC);
    p.surface = Rgb(0xFCFCFC);
    p.container = Rgb(0xF3F3F3);
    p.high = Rgb(0xECECEC);
    p.highest = Rgb(0xE5E5E5);
    p.text = Rgb(0x1C1C1C);
    p.textDim = Rgb(0x4A4A4A);
    p.outline = Rgb(0x767676);
    p.outlineVar = Rgb(0xCFCFCF);
  }
}

// Factory fills are curated constants, checked in both themes. Only custom
// colours pass through the adaptive contrast pipeline below.
Palette FactoryPalette(bool dark, ColorKind kind) {
  Palette p;
  p.dark = dark;
  NeutralSurfaces(p, dark);
  bool const pink = kind == ColorKind::NeonPink;
  // one shade per theme (dark or light) for each of the two palettes
  auto const shade = [dark](uint32_t onDark, uint32_t onLight) { return dark ? onDark : onLight; };
  p.primary = Rgb(pink ? shade(0xBE4A96, 0xB5328B) : shade(0x4574CB, 0x3259A3));
  p.secondary = Rgb(pink ? shade(0x10809B, 0x0D697E) : shade(0xBC5745, 0x453694));
  p.tertiary = Rgb(pink ? shade(0x10865A, 0x0B6C4F) : shade(0x707C31, 0x6D338C));
  p.glowA = p.primary;
  p.glowB = p.secondary;
  return p;
}
// Keep accents readable against neutral surfaces, including full-range pasted colours.
// `accent` moved only as far as it needs to be clearly visible (3:1) on `surface`: lighter on a
// dark surface, darker on a light one
Color Readable(Color accent, Color surface, bool darkSurface) {
  float h = 0, s = 0, v = 0;
  ToHsv(accent, h, s, v);
  auto const contrast = [&](Color c) {
    float const a = Luminance(c), b = Luminance(surface);
    return (std::max(a, b) + 0.05f) / (std::min(a, b) + 0.05f);
  };
  for (int step = 0; step < 160 && contrast(accent) < 3.0f; ++step) {
    if (darkSurface) {
      if (v < 1.0f)
        v = std::min(1.0f, v + 0.02f);
      else
        s = std::max(0.0f, s - 0.03f);
    } else {
      v = std::max(0.0f, v - 0.02f);
    }
    accent = FromHsv(h, s, v);
  }
  return accent;
}

// Rich fills use white controls for every hue. Keep the seed hue and saturation, lowering
// luminance only when white would lose contrast. The stored user colour is never changed.
Color WhiteControlAccent(Color seed) {
  if (Luminance(seed) <= 0.18f) return seed;
  float low = 0, high = 1;
  for (int i = 0; i < 24; ++i) {
    float const t = (low + high) / 2;
    if (Luminance(Mix(Rgb(0), seed, t)) > 0.18f)
      high = t;
    else
      low = t;
  }
  return Mix(Rgb(0), seed, low);
}

Palette CustomPalette(Color seed, bool light) {
  float h = 0, s = 0, v = 0;
  ToHsv(seed, h, s, v);
  Palette p;
  p.dark = !light;
  NeutralSurfaces(p, !light);
  // Preserve pasted saturation/brightness; change only colours that would disappear.
  p.primary = Readable(seed, p.highest, !light);
  p.secondary = Readable(FromHsv(h + 30, s, v), p.highest, !light);
  p.tertiary = Readable(FromHsv(h + 60, s, v), p.highest, !light);
  p.glowA = p.primary;
  p.glowB = p.secondary;
  return p;
}

}  // namespace

Color ControlAccent(Color seed) {
  float h = 0, s = 0, v = 0;
  ToHsv(seed, h, s, v);
  return WhiteControlAccent(FromHsv(h, s * 0.9f, v));
}

Palette BuildPalette(bool dark, ColorKind kind, Color custom) {
  Palette p;
  if (kind == ColorKind::Custom) {
    p = CustomPalette(custom, !dark);
    p.primary = ControlAccent(p.primary);
    p.secondary = ControlAccent(p.secondary);
    p.tertiary = ControlAccent(p.tertiary);
  } else {
    p = FactoryPalette(dark, kind);
  }
  p.onPrimary = p.onSecondary = p.onTertiary = Rgb(0xFFFFFF);
  if (dark) {
    p.bg = Rgb(0x000000);
    p.surface = Rgb(0x000000);
    p.container = Rgb(0x121212);
    p.high = Rgb(0x181818);
    p.highest = Rgb(0x1E1E1E);
  }
  p.primarySoft = WithAlpha(p.primary, p.dark ? 0x30 / 255.0f : 0x28 / 255.0f);
  p.primaryFaint = WithAlpha(p.primary, p.dark ? 0x16 / 255.0f : 0x12 / 255.0f);
  p.hover = p.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 0x16 / 255.0f}
                   : Color{.r = 0, .g = 0, .b = 0, .a = 0x10 / 255.0f};
  p.pressed = p.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 0x2A / 255.0f}
                     : Color{.r = 0, .g = 0, .b = 0, .a = 0x20 / 255.0f};
  p.scrim = p.dark ? Color{.r = 0, .g = 0, .b = 0, .a = 0xB0 / 255.0f}
                   : Color{.r = 1, .g = 1, .b = 1, .a = 0x90 / 255.0f};
  return p;
}

namespace {

Palette& CurrentPalette() {
  static Palette palette = BuildPalette(true, ColorKind::Default, Color{});
  return palette;
}

}  // namespace

Palette BuildHighContrastPalette(Color background, Color text, Color highlight, Color onHighlight,
                                 Color disabled) {
  Palette palette;
  palette.highContrast = true;
  palette.dark = Luminance(background) < 0.5f;
  palette.bg = palette.surface = palette.container = background;
  palette.high = palette.highest = background;
  palette.text = text;
  palette.textDim = disabled;
  palette.outline = palette.outlineVar = text;
  palette.primary = palette.secondary = palette.tertiary = highlight;
  palette.onPrimary = palette.onSecondary = palette.onTertiary = onHighlight;
  palette.primarySoft = palette.primaryFaint = background;
  palette.hover = palette.pressed = WithAlpha(text, 0.2f);
  palette.scrim = WithAlpha(background, 0.9f);
  palette.glowA = palette.glowB = WithAlpha(background, 0);
  return palette;
}

const Palette& Pal() {
  return CurrentPalette();
}
namespace {
uint32_t& PaletteCounter() {
  static uint32_t value = 1;
  return value;
}
}  // namespace
void SetPalette(const Palette& p) {
  CurrentPalette() = p;
  ++PaletteCounter();
}
uint32_t PaletteVersion() {
  return PaletteCounter();
}

bool SystemPrefersDark() {
  DWORD v = 1, sz = sizeof(v);
  if (RegGetValueW(HKEY_CURRENT_USER,
                   L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                   L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz) != ERROR_SUCCESS)
    return true;
  return v == 0;
}

}  // namespace cr
