// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/AudioEngine.h"
#include "audio/EqHeadroom.h"

#include <bit>

namespace vw {
void AudioEngine::setProtectionSettings(const ProtectionSettings& settings) {
  for (size_t i = 0; i < settings.presets.size(); ++i) {
    auto const& preset = settings.presets[i];
    uint64_t const packed = uint64_t{std::bit_cast<uint32_t>(preset.speed)} |
                            (uint64_t{std::bit_cast<uint32_t>(preset.pitch)} << 32U);
    m_protectionPresets[i].store(packed, std::memory_order_relaxed);
  }
  m_protectionEnabled.store(settings.enabled, std::memory_order_relaxed);
  m_protectionKind.store(settings.kind, std::memory_order_relaxed);
  m_normalSafety.store(settings.normalSafety, std::memory_order_relaxed);
  m_autoHeadroom.store(settings.eqHeadroom, std::memory_order_relaxed);
}
ProtectionSettings AudioEngine::protectionSettings() const {
  ProtectionSettings result;
  result.kind = m_protectionKind.load(std::memory_order_relaxed);
  result.enabled = m_protectionEnabled.load(std::memory_order_relaxed);
  result.normalSafety = m_normalSafety.load(std::memory_order_relaxed);
  result.eqHeadroom = m_autoHeadroom.load(std::memory_order_relaxed);
  for (size_t i = 0; i < result.presets.size(); ++i) {
    uint64_t const packed = m_protectionPresets[i].load(std::memory_order_relaxed);
    result.presets[i] = {.speed = std::bit_cast<float>(static_cast<uint32_t>(packed)),
                         .pitch = std::bit_cast<float>(static_cast<uint32_t>(packed >> 32U))};
  }
  return result;
}
void AudioEngine::updateEqHeadroom() {
  std::array<float, 10> gains{};
  for (size_t i = 0; i < gains.size(); ++i)
    gains[i] = m_eqGain[i].load();
  m_eqHeadroomGain.store(EqHeadroomGain(gains, m_rate), std::memory_order_release);
}
}  // namespace vw
