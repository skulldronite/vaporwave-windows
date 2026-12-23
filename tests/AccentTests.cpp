// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "gfx/Accent.h"
#include "ui/AccentRoles.h"

#include <cmath>
#include <vector>

namespace vw::tests {
namespace {
using namespace cr;

constexpr unsigned kSide = 64;

struct Rgb8 {
  uint8_t r, g, b;
};

// a kSide x kSide picture; `paint(x, y)` gives each pixel's colour
template <class F>
std::vector<uint8_t> Picture(F paint) {
  std::vector<uint8_t> bgra(size_t{kSide} * kSide * 4);
  for (unsigned y = 0; y < kSide; ++y) {
    for (unsigned x = 0; x < kSide; ++x) {
      Rgb8 const c = paint(x, y);
      uint8_t* p = &bgra[(size_t{y} * kSide + x) * 4];
      p[0] = c.b;
      p[1] = c.g;
      p[2] = c.r;
      p[3] = 255;
    }
  }
  return bgra;
}

void Hsv(const float rgb[3], float& h, float& s, float& v) {
  ToHsv(Color{.r = rgb[0], .g = rgb[1], .b = rgb[2], .a = 1}, h, s, v);
}

// A sunset over a dark silhouette and dark ground: the colour is the sunset's orange, not the muddy
// brown that averaging in the darkness gives.
void VividPartsDecide() {
  auto const pic = Picture([](unsigned x, unsigned y) -> Rgb8 {
    if (y > 44) return {.r = 6, .g = 12, .b = 6};                      // dark ground
    if (x > 20 && x < 40 && y > 14) return {.r = 8, .g = 10, .b = 8};  // dark silhouette
    return {.r = static_cast<uint8_t>(235 - y),
            .g = static_cast<uint8_t>(110 + y),
            .b = 30};  // orange sky
  });
  float rgb[3] = {-1, 0, 0};
  ComputeAccent(pic, rgb, kSide);
  float h = 0, s = 0, v = 0;
  Hsv(rgb, h, s, v);
  Check(h > 15 && h < 45, "the hue is the sky's orange");
  Check(s >= 0.55f && v >= 0.6f, "the colour is rich and bright, not muddy");
}

void GreyStaysGrey() {
  auto const pic = Picture([](unsigned x, unsigned y) -> Rgb8 {
    auto const g = static_cast<uint8_t>(40 + (x + y) * 160 / (2 * kSide));
    return {.r = g, .g = g, .b = g};
  });
  float rgb[3] = {-1, 0, 0};
  ComputeAccent(pic, rgb, kSide);
  float h = 0, s = 0, v = 0;
  Hsv(rgb, h, s, v);
  Check(s < 0.05f, "no colour is invented for a grey picture");
  Check(v > 0.2f && v < 0.9f, "its brightness is the picture's");
}

void TwoHuesLargestWins() {
  auto const pic = Picture([](unsigned x, unsigned) -> Rgb8 {
    return x < 44 ? Rgb8{.r = 20, .g = 90, .b = 230}
                  : Rgb8{.r = 230, .g = 30, .b = 40};  // mostly blue, some red
  });
  float rgb[3] = {-1, 0, 0};
  ComputeAccent(pic, rgb, kSide);
  float h = 0, s = 0, v = 0;
  Hsv(rgb, h, s, v);
  Check(h > 200 && h < 235, "the larger colour area gives the colour");
}

void RolesAreReadable() {
  Color const darkSurface = Rgb(0x16161B), lightSurface = Rgb(0xFCF7FD);
  int checked = 0;
  for (int hue = 0; hue < 360; hue += 20) {
    for (float const s : {0.0f, 0.15f, 0.4f, 0.7f, 1.0f}) {
      for (float const v : {0.15f, 0.4f, 0.7f, 1.0f}) {
        Color const cover = FromHsv(static_cast<float>(hue), s, v);
        AccentRoles const dark = DeriveAccentRoles(cover, darkSurface, true, Rgb(0x4C7DD9));
        AccentRoles const light = DeriveAccentRoles(cover, lightSurface, false, Rgb(0x4C7DD9));
        Check(ContrastRatio(dark.onFill, dark.fill) >= 4.5f, "the icon reads on the fill");
        Check(ContrastRatio(light.onFill, light.fill) >= 4.5f,
              "the icon reads on the fill (light)");
        Check(dark.onFill.r == 1 && light.onFill.r == 1,
              "cover-driven controls consistently use white foregrounds");
        Check(ContrastRatio(dark.ink, darkSurface) >= 3.0f, "the ink stands out on a dark surface");
        Check(ContrastRatio(light.ink, lightSurface) >= 3.0f,
              "the ink stands out on a light surface");
        if (s >= 0.4f && v >= 0.4f) {
          float h1 = 0, s1 = 0, v1 = 0;
          ToHsv(dark.fill, h1, s1, v1);
          float const diff = std::fabs(h1 - static_cast<float>(hue));
          Check(std::min(diff, 360 - diff) < 6.0f, "the fill keeps the cover's hue");
          Check(s1 >= 0.4499f, "a coloured fill retains colour after the 10% softening");
        }
        ++checked;
      }
    }
  }
  Check(checked == 18 * 5 * 4, "every combination was checked");
}

void GreyRolesUseTheme() {
  Color const grey = Rgb(0x808080);
  for (bool const dark : {false, true}) {
    Color const surface = dark ? Rgb(0x111111) : Rgb(0xFCF7FD);
    for (Color const theme : {Rgb(0x4C7DD9), Rgb(0xD94C9F), Rgb(0x319D76)}) {
      auto const roles = DeriveAccentRoles(grey, surface, dark, theme);
      auto const expected = DeriveAccentRoles(theme, surface, dark, theme);
      Near(roles.ink.r, expected.ink.r, 1e-6);
      Near(roles.ink.g, expected.ink.g, 1e-6);
      Near(roles.fill.b, expected.fill.b, 1e-6);
      float h = 0, s = 0, v = 0;
      ToHsv(roles.ink, h, s, v);
      Check(s > 0.35f,
            "active controls use a coloured theme accent, distinct from neutral inactive icons");
      Check(ContrastRatio(roles.ink, surface) >= 3, "fallback ink remains readable in both themes");
    }
  }
}

void SmallColourDetail() {
  auto const pic = Picture([](unsigned x, unsigned y) -> Rgb8 {
    if (x >= 51 && x < 55 && y >= 52 && y < 58) return {.r = 240, .g = 220, .b = 35};
    return {.r = 130, .g = 130, .b = 130};
  });
  float rgb[3] = {-1, 0, 0};
  ComputeAccent(pic, rgb, kSide);
  float h = 0, s = 0, v = 0;
  Hsv(rgb, h, s, v);
  Check(h > 45 && h < 65 && s >= 0.55f, "small yellow lettering survives a mostly grey cover");
}

void WeakHueIsStrengthened() {
  auto const pic =
      Picture([](unsigned, unsigned) -> Rgb8 { return {.r = 190, .g = 180, .b = 175}; });
  float rgb[3] = {-1, 0, 0};
  ComputeAccent(pic, rgb, kSide);
  float h = 0, s = 0, v = 0;
  Hsv(rgb, h, s, v);
  Near(s, 0.55, 1e-5);
  Check(h > 15 && h < 25 && v >= 0.6f,
        "a consistent weak warm hue is strengthened without inventing a different hue");
}

void NoiseDoesNotChooseAccent() {
  auto const pic = Picture([](unsigned x, unsigned y) -> Rgb8 {
    if (y == 17 && x % 8 == 0) return {.r = 240, .g = 220, .b = 35};  // isolated coloured speckles
    auto const delta = static_cast<uint8_t>((x + y) % 4);
    return {
        .r = static_cast<uint8_t>(130 + delta), .g = 130, .b = static_cast<uint8_t>(130 - delta)};
  });
  float rgb[3] = {-1, 0, 0};
  ComputeAccent(pic, rgb, kSide);
  float h = 0, s = 0, v = 0;
  Hsv(rgb, h, s, v);
  Check(s < 0.05f, "isolated speckles and tiny channel noise do not supply an accent");
}

void NavigationContrast() {
  for (bool const dark : {false, true}) {
    for (int hue = 0; hue < 360; hue += 5) {
      for (float const value : {0.0f, 0.15f, 0.5f, 1.0f}) {
        auto const palette =
            BuildPalette(dark, ColorKind::Custom, FromHsv(static_cast<float>(hue), 0.8f, value));
        Color const surface = Mix(palette.bg, palette.primary, palette.primarySoft.a);
        Check(ContrastRatio(NavigationInk(palette), surface) >= 6.999f,
              "selected navigation label and icon remain readable across accent colours");
        for (float const hoverPress : {0.07f, 0.13f, 0.20f}) {
          Color const tint = Rgb(dark ? 0xffffff : 0);
          Color const chip =
              Mix(Mix(palette.high, tint, hoverPress), palette.primarySoft, palette.primarySoft.a);
          Check(ContrastRatio(ReadableAccentInk(palette.primary, chip), chip) >= 4.499f,
                "selected chip labels retain contrast at rest, hover and press");
        }
      }
    }
  }
  for (bool const dark : {false, true})
    for (auto const kind : {ColorKind::Default, ColorKind::NeonPink}) {
      auto const palette = BuildPalette(dark, kind, Rgb(0));
      float h = 0, s = 0, v = 0;
      ToHsv(palette.primary, h, s, v);
      Check(s >= 0.567f, "factory accents retain a moderated saturation boost");
      Check(ContrastRatio(palette.primary, palette.onPrimary) >= 4.5f,
            "richer factory fills retain white-control contrast");
    }
  for (int hue = 0; hue < 360; hue += 30) {
    float h = 0, s = 0, v = 0;
    ToHsv(ControlAccent(FromHsv(static_cast<float>(hue), 0.7325f, 0.85f)), h, s, v);
    Near(s, 0.65925f, 1e-5);
  }
  auto const hc =
      BuildHighContrastPalette(Rgb(0), Rgb(0xffffff), Rgb(0xffff00), Rgb(0), Rgb(0x808080));
  Check(ContrastRatio(NavigationInk(hc), hc.primary) >= 4.5f,
        "navigation uses the system foreground on its solid high-contrast highlight");
}

}  // namespace

std::span<const Case> AccentCases() {
  static const Case cases[] = {
      {.name = "accent-vivid-parts", .run = VividPartsDecide},
      {.name = "accent-grey-stays-grey", .run = GreyStaysGrey},
      {.name = "accent-largest-hue-wins", .run = TwoHuesLargestWins},
      {.name = "accent-roles-readable", .run = RolesAreReadable},
      {.name = "accent-navigation-contrast", .run = NavigationContrast},
      {.name = "accent-small-colour-detail", .run = SmallColourDetail},
      {.name = "accent-weak-hue-strengthened", .run = WeakHueIsStrengthened},
      {.name = "accent-rejects-noise", .run = NoiseDoesNotChooseAccent},
      {.name = "accent-grey-theme-fallback", .run = GreyRolesUseTheme}};
  return cases;
}
}  // namespace vw::tests
