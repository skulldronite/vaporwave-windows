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
    return Color{
        .r = a.r + (b.r - a.r) * t, .g = a.g + (b.g - a.g) * t, .b = a.b + (b.b - a.b) * t, .a = a.a + (b.a - a.a) * t};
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
    auto const lin = [](float v) { return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * lin(c.r) + 0.7152f * lin(c.g) + 0.0722f * lin(c.b);
}

namespace {

Palette NeonPalette() {
    Palette p;
    p.dark = true;
    p.bg = Rgb(0x0B0813);
    p.surface = Rgb(0x130E20);
    p.container = Rgb(0x181228);
    p.high = Rgb(0x201934);
    p.highest = Rgb(0x2A2144);
    p.text = Rgb(0xEFE9F7);
    p.textDim = Rgb(0xCBC0DB);
    p.outline = Rgb(0x8E83A1);
    p.outlineVar = Rgb(0x453D57);
    p.primary = Rgb(0xFF71CE);
    p.onPrimary = Rgb(0x380036);
    p.secondary = Rgb(0x01CDFE);
    p.onSecondary = Rgb(0x003646);
    p.tertiary = Rgb(0x05FFA1);
    p.onTertiary = Rgb(0x003821);
    p.glowA = p.primary;
    p.glowB = p.secondary;
    return p;
}
Palette LightPalette() {
    Palette p;
    p.dark = false;
    p.bg = Rgb(0xFCF7FD);
    p.surface = Rgb(0xFCF7FD);
    p.container = Rgb(0xF3EDF6);
    p.high = Rgb(0xEEE7F1);
    p.highest = Rgb(0xE8E1EB);
    p.text = Rgb(0x1F1A24);
    p.textDim = Rgb(0x4C444F);
    p.outline = Rgb(0x7E7381);
    p.outlineVar = Rgb(0xD0C3D2);
    p.primary = Rgb(0xB52A88);
    p.onPrimary = Rgb(0xFFFFFF);
    p.secondary = Rgb(0x00677E);
    p.onSecondary = Rgb(0xFFFFFF);
    p.tertiary = Rgb(0x006C4C);
    p.onTertiary = Rgb(0xFFFFFF);
    p.glowA = Rgb(0xFF1FA8);
    p.glowB = Rgb(0x01A6D6);
    return p;
}
Palette NeutralDarkPalette(Color accent) {
    Palette p;
    p.dark = true;
    p.bg = Rgb(0x101014);
    p.surface = Rgb(0x16161B);
    p.container = Rgb(0x1C1C22);
    p.high = Rgb(0x24242B);
    p.highest = Rgb(0x2D2D35);
    p.text = Rgb(0xEDEDF2);
    p.textDim = Rgb(0xB9B9C4);
    p.outline = Rgb(0x7F7F8C);
    p.outlineVar = Rgb(0x3B3B45);
    p.primary = accent;
    p.onPrimary = Luminance(accent) > 0.35f ? Rgb(0x14000F) : Rgb(0xFFFFFF);
    float h = NAN, s = NAN, v = NAN;
    ToHsv(accent, h, s, v);
    p.secondary = FromHsv(h + 150, 0.6f, 0.95f);
    p.onSecondary = Rgb(0x00202A);
    p.tertiary = FromHsv(h + 210, 0.55f, 0.95f);
    p.onTertiary = Rgb(0x002117);
    p.glowA = p.primary;
    p.glowB = p.secondary;
    return p;
}
// Only the hue is chosen; saturation and brightness are kept in a readable range and the surfaces stay nearly neutral.
Palette CustomPalette(Color seed, bool light) {
    float h = NAN, s = NAN, v = NAN;
    ToHsv(seed, h, s, v);
    Palette p;
    p.dark = !light;
    if (!light) {
        p.primary = FromHsv(h, std::clamp(s, 0.25f, 1.0f), std::clamp(v, 0.62f, 1.0f));
        p.onPrimary = Luminance(p.primary) > 0.35f ? FromHsv(h, 0.9f, 0.16f) : Rgb(0xFFFFFF);
        p.bg = FromHsv(h, 0.07f, 0.065f);
        p.surface = FromHsv(h, 0.07f, 0.085f);
        p.container = FromHsv(h, 0.07f, 0.115f);
        p.high = FromHsv(h, 0.07f, 0.15f);
        p.highest = FromHsv(h, 0.07f, 0.19f);
        p.text = FromHsv(h, 0.03f, 0.94f);
        p.textDim = FromHsv(h, 0.07f, 0.78f);
        p.outline = FromHsv(h, 0.07f, 0.55f);
        p.outlineVar = FromHsv(h, 0.09f, 0.30f);
    } else {
        p.primary = FromHsv(h, std::clamp(s, 0.45f, 1.0f), std::clamp(v, 0.35f, 0.78f));
        p.onPrimary = Rgb(0xFFFFFF);
        p.bg = FromHsv(h, 0.02f, 0.99f);
        p.surface = FromHsv(h, 0.02f, 0.99f);
        p.container = FromHsv(h, 0.03f, 0.955f);
        p.high = FromHsv(h, 0.035f, 0.93f);
        p.highest = FromHsv(h, 0.04f, 0.91f);
        p.text = FromHsv(h, 0.15f, 0.12f);
        p.textDim = FromHsv(h, 0.10f, 0.30f);
        p.outline = FromHsv(h, 0.08f, 0.50f);
        p.outlineVar = FromHsv(h, 0.08f, 0.82f);
    }
    p.secondary = FromHsv(h + 40, light ? 0.8f : 0.5f, light ? 0.55f : 0.95f);
    p.onSecondary = light ? Rgb(0xFFFFFF) : Rgb(0x10101A);
    p.tertiary = FromHsv(h + 190, light ? 0.8f : 0.5f, light ? 0.5f : 0.95f);
    p.onTertiary = light ? Rgb(0xFFFFFF) : Rgb(0x10101A);
    p.glowA = FromHsv(h, 0.7f, 1.0f);
    p.glowB = FromHsv(h + 60, 0.7f, 1.0f);
    return p;
}

}  // namespace

Palette BuildPalette(bool dark, bool oled, ColorKind kind, Color custom) {
    const Color defaultAccent = Rgb(0x4C7DD9);
    Palette p;
    switch (kind) {
    case ColorKind::NeonPink:
        p = dark ? NeonPalette() : LightPalette();
        break;
    case ColorKind::Custom:
        p = CustomPalette(custom, !dark);
        break;
    default:
        p = dark ? NeutralDarkPalette(defaultAccent) : CustomPalette(defaultAccent, true);
        break;
    }
    if (dark && oled) {
        p.bg = Rgb(0x000000);
        p.surface = Rgb(0x000000);
        p.container = Rgb(0x121212);
        p.high = Rgb(0x181818);
        p.highest = Rgb(0x1E1E1E);
    }
    p.primarySoft = WithAlpha(p.primary, p.dark ? 0x30 / 255.0f : 0x28 / 255.0f);
    p.primaryFaint = WithAlpha(p.primary, p.dark ? 0x16 / 255.0f : 0x12 / 255.0f);
    p.hover =
        p.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 0x16 / 255.0f} : Color{.r = 0, .g = 0, .b = 0, .a = 0x10 / 255.0f};
    p.pressed =
        p.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 0x2A / 255.0f} : Color{.r = 0, .g = 0, .b = 0, .a = 0x20 / 255.0f};
    p.scrim =
        p.dark ? Color{.r = 0, .g = 0, .b = 0, .a = 0xB0 / 255.0f} : Color{.r = 1, .g = 1, .b = 1, .a = 0x90 / 255.0f};
    return p;
}

namespace {

Palette& CurrentPalette() {
    static Palette palette = BuildPalette(true, false, ColorKind::Default, Color{});
    return palette;
}

}  // namespace

Palette BuildHighContrastPalette(Color background, Color text, Color highlight, Color onHighlight, Color disabled) {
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
void SetPalette(const Palette& p) {
    CurrentPalette() = p;
}

bool SystemPrefersDark() {
    DWORD v = 1, sz = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz) != ERROR_SUCCESS)
        return true;
    return v == 0;
}

}  // namespace cr
