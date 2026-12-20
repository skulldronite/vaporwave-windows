// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Colours and the palette the whole interface reads from. The palettes are the same ones the WinUI
// app uses (Material 3 style: bg / surface / container levels, text, outline, primary / secondary /
// tertiary).
#include <cstdint>

namespace cr {

struct Color {
  float r = 0, g = 0, b = 0, a = 1;
};

Color Rgb(uint32_t hex, float a = 1.0f);
Color WithAlpha(Color c, float a);
Color Mix(Color a, Color b, float t);
Color FromHsv(float h, float s, float v);
void ToHsv(Color c, float& h, float& s, float& v);
float Luminance(Color c);
Color ControlAccent(Color seed);  // soften saturation 10%, preserve hue and white-control contrast

struct Palette {
  bool dark = true;
  bool highContrast = false;
  Color bg, surface, container, high, highest;
  Color text, textDim, outline, outlineVar;
  Color primary, onPrimary, secondary, onSecondary, tertiary, onTertiary;
  Color glowA, glowB;
  Color primarySoft, primaryFaint, hover, pressed, scrim;  // derived
};

enum class ColorKind : std::uint8_t { Default = 0, NeonPink = 1, Custom = 2 };

Palette BuildPalette(bool dark, ColorKind kind, Color custom);
Palette BuildHighContrastPalette(Color background, Color text, Color highlight, Color onHighlight,
                                 Color disabled);

const Palette& Pal();
void SetPalette(const Palette& p);
uint32_t PaletteVersion();  // goes up whenever the palette is replaced (cached pictures go stale)
bool SystemPrefersDark();

}  // namespace cr
