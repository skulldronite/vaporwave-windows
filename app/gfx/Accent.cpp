// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/Accent.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cr {

namespace {

constexpr int kBins = 36;            // hue buckets of 10 degrees
constexpr size_t kPixelStep = 7;     // every 7th pixel is plenty for a colour
constexpr float kMinValue = 0.28f;   // darker pixels are shadow, not colour
constexpr float kMinSat = 0.22f;     // greyer pixels are not colour either
constexpr float kMinShare = 0.015f;  // fast-pass share needed before looking for smaller details
constexpr float kWantedSat = 0.55f;  // the result is at least this rich

struct Sum {
  double r = 0, g = 0, b = 0, w = 0;
  size_t count = 0;
  void add(float pr, float pg, float pb, float weight) {
    r += double{pr} * weight;
    g += double{pg} * weight;
    b += double{pb} * weight;
    w += weight;
    ++count;
  }
};

float HueOf(float r, float g, float b, float mx, float chroma) {
  float h = 0;
  if (mx == r)
    h = std::fmod((g - b) / chroma, 6.0f);
  else if (mx == g)
    h = (b - r) / chroma + 2.0f;
  else
    h = (r - g) / chroma + 4.0f;
  h *= 60.0f;
  return h < 0 ? h + 360.0f : h;
}

// the colour with at least `kWantedSat` saturation and some brightness, hue unchanged
void Enrich(float& r, float& g, float& b) {
  float const mx = std::max({r, g, b}), mn = std::min({r, g, b});
  float const chroma = mx - mn;
  if (chroma <= 0.0f || mx <= 0.0f) return;
  float const h = HueOf(r, g, b, mx, chroma);
  float const s = std::max(chroma / mx, kWantedSat);
  float const v = std::max(mx, 0.6f);
  float const c = v * s;
  float const x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
  float const m = v - c;
  float pr = 0, pg = 0, pb = 0;
  switch (static_cast<int>(h / 60.0f) % 6) {
    case 0:
      pr = c;
      pg = x;
      break;
    case 1:
      pr = x;
      pg = c;
      break;
    case 2:
      pg = c;
      pb = x;
      break;
    case 3:
      pg = x;
      pb = c;
      break;
    case 4:
      pr = x;
      pb = c;
      break;
    default:
      pr = c;
      pb = x;
      break;
  }
  r = pr + m;
  g = pg + m;
  b = pb + m;
}

// The winning hue includes its neighbours so bucket boundaries do not split a colour.
bool Pick(const std::array<Sum, kBins>& bins, size_t minimum, float rgb[3]) {
  Sum best;
  for (int k = 0; k < kBins; ++k) {
    Sum pick;
    for (int d = -1; d <= 1; ++d) {
      auto const& bin = bins[static_cast<size_t>((k + d + kBins) % kBins)];
      pick.r += bin.r;
      pick.g += bin.g;
      pick.b += bin.b;
      pick.w += bin.w;
      pick.count += bin.count;
    }
    if (pick.count >= minimum && pick.w > best.w) best = pick;
  }
  if (best.w <= 0) return false;
  rgb[0] = static_cast<float>(best.r / best.w);
  rgb[1] = static_cast<float>(best.g / best.w);
  rgb[2] = static_cast<float>(best.b / best.w);
  Enrich(rgb[0], rgb[1], rgb[2]);
  return true;
}

struct Pixel {
  float r = 0, g = 0, b = 0, hue = 0, chroma = 0;
  bool usable = false;
};
Pixel Candidate(const std::vector<uint8_t>& bgra, size_t at, bool weak) {
  size_t const i = at * 4;
  float const a = static_cast<float>(bgra[i + 3]) / 255;
  if (a < 0.5f) return {};
  Pixel p;
  p.r = std::min(1.0f, static_cast<float>(bgra[i + 2]) / 255 / a);
  p.g = std::min(1.0f, static_cast<float>(bgra[i + 1]) / 255 / a);
  p.b = std::min(1.0f, static_cast<float>(bgra[i]) / 255 / a);
  float const v = std::max({p.r, p.g, p.b});
  p.chroma = v - std::min({p.r, p.g, p.b});
  p.usable = v >= (weak ? 0.12f : kMinValue) && p.chroma >= (weak ? 0.035f : 0.06f) &&
             p.chroma / v >= (weak ? 0.06f : kMinSat);
  if (p.usable) p.hue = HueOf(p.r, p.g, p.b, v, p.chroma);
  return p;
}

// Scan every pixel for details the fast pass can miss. Require nearby pixels of the same hue,
// enough support in the winning hue group, and real chroma rather than rounding/JPEG speckles.
bool DetailAccent(const std::vector<uint8_t>& bgra, size_t width, bool weak, float rgb[3]) {
  size_t const pixels = bgra.size() / 4;
  if (width == 0 || width > pixels) width = pixels;
  std::array<Sum, kBins> bins{};
  for (size_t i = 0; i < pixels; ++i) {
    Pixel const p = Candidate(bgra, i, weak);
    if (!p.usable) continue;
    auto const similar = [&](size_t at) {
      Pixel const other = Candidate(bgra, at, weak);
      float const distance = std::fabs(p.hue - other.hue);
      return other.usable && std::min(distance, 360 - distance) <= 20;
    };
    bool const supported = (i % width > 0 && similar(i - 1)) ||
                           (i % width + 1 < width && i + 1 < pixels && similar(i + 1)) ||
                           (i >= width && similar(i - width)) ||
                           (i + width < pixels && similar(i + width));
    if (!supported) continue;
    auto const bin = static_cast<size_t>(p.hue / 10) % kBins;
    bins[bin].add(p.r, p.g, p.b, p.chroma);
  }
  size_t const minimum = std::max(size_t{8}, pixels / 10000);
  return Pick(bins, minimum, rgb);
}

}  // namespace

void ComputeAccent(const std::vector<uint8_t>& bgra, float rgb[3], size_t width) {
  std::array<Sum, kBins> bins{};
  Sum everything;
  size_t samples = 0, vivid = 0;
  for (size_t i = 0; i + 3 < bgra.size(); i += size_t{4} * kPixelStep) {
    float const a = static_cast<float>(bgra[i + 3]) / 255.0f;
    if (a < 0.5f) continue;
    float const b = std::min(1.0f, static_cast<float>(bgra[i]) / 255.0f / a);
    float const g = std::min(1.0f, static_cast<float>(bgra[i + 1]) / 255.0f / a);
    float const r = std::min(1.0f, static_cast<float>(bgra[i + 2]) / 255.0f / a);
    ++samples;
    everything.add(r, g, b, 1.0f);
    float const mx = std::max({r, g, b}), chroma = mx - std::min({r, g, b});
    if (mx < kMinValue || chroma / mx < kMinSat) continue;
    ++vivid;
    float const weight = (chroma / mx) * mx;  // saturated and bright pixels count most
    int const bin = static_cast<int>(HueOf(r, g, b, mx, chroma) / 10.0f) % kBins;
    bins[static_cast<size_t>(bin)].add(r, g, b, weight);
  }
  if (samples == 0) return;
  if (vivid >= 8 && static_cast<float>(vivid) >= kMinShare * static_cast<float>(samples) &&
      Pick(bins, 0, rgb))
    return;
  if (DetailAccent(bgra, width, false, rgb) || DetailAccent(bgra, width, true, rgb)) return;
  // Retain neutral image data; the UI resolves a colourless result to the current theme.
  rgb[0] = static_cast<float>(everything.r / everything.w);
  rgb[1] = static_cast<float>(everything.g / everything.w);
  rgb[2] = static_cast<float>(everything.b / everything.w);
}

}  // namespace cr
