// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"

#include "TestSupport.h"

#include <cmath>
#include <numbers>

namespace vw::tests {

void AppendLe32(Bytes& bytes, uint32_t value) {
  for (unsigned shift = 0; shift < 32; shift += 8)
    bytes.push_back(static_cast<uint8_t>((value >> shift) & 255u));
}

void AppendBe32(Bytes& bytes, uint32_t value) {
  for (unsigned const shift : {24u, 16u, 8u, 0u})
    bytes.push_back(static_cast<uint8_t>((value >> shift) & 255u));
}

void AppendText(Bytes& bytes, std::string_view text) {
  bytes.insert(bytes.end(), text.begin(), text.end());
}

Bytes MakeWave(double seconds, uint32_t rate) {
  auto const frames = static_cast<uint32_t>(seconds * rate);
  Bytes bytes;
  AppendText(bytes, "RIFF");
  AppendLe32(bytes, 36 + frames * 4);
  AppendText(bytes, "WAVEfmt ");
  AppendLe32(bytes, 16);
  bytes.insert(bytes.end(), {1, 0, 2, 0});
  AppendLe32(bytes, rate);
  AppendLe32(bytes, rate * 4);
  bytes.insert(bytes.end(), {4, 0, 16, 0});
  AppendText(bytes, "data");
  AppendLe32(bytes, frames * 4);
  for (uint32_t frame = 0; frame < frames; ++frame) {
    double const phase = 2 * std::numbers::pi * 440 * frame / rate;
    auto const sample = static_cast<int16_t>(std::sin(phase) * 8192);
    for (int16_t const value : {sample, static_cast<int16_t>(-sample)}) {
      auto const bits = static_cast<uint16_t>(value);
      bytes.push_back(static_cast<uint8_t>(bits & 255u));
      bytes.push_back(static_cast<uint8_t>(bits >> 8u));
    }
  }
  return bytes;
}

std::filesystem::path WriteWave(std::string_view name, double seconds) {
  auto const path = TestPath(name);
  WriteBytes(path, MakeWave(seconds));
  return path;
}

}  // namespace vw::tests
