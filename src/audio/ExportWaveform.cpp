// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/Decoder.h"
#include "audio/ExportAudio.h"
#include "util/Apartment.h"
#include "util/FileStamp.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <mutex>

namespace vw {
namespace {
struct CachedEnvelope {
  std::string path;
  FileStamp stamp;
  double duration = 0;
  ExportEnvelope data;
};
std::mutex& CacheMutex() {
  static std::mutex value;
  return value;
}
// Eight envelopes, about 512 KiB total.
std::deque<CachedEnvelope>& Cache() {
  static std::deque<CachedEnvelope> value;
  return value;
}
}  // namespace
ExportEnvelope ReadExportWaveform(const Track& track, const std::atomic<bool>& cancel,
                                  const ExportEnvelopeUpdate& update) {
  const ComApartment apartment;
  if (!CanExportAudio(track) || track.durationSec <= 0 || cancel.load()) return {};
  auto const path = PathFromUtf8(track.path);
  FileStamp const stamp = FileStamp::Of(path);
  ExportEnvelope hit;
  {
    std::scoped_lock const lock(CacheMutex());
    auto const found = std::ranges::find_if(Cache(), [&](auto const& entry) {
      return entry.path == track.path && entry.stamp == stamp &&
             entry.duration == track.durationSec;
    });
    if (found != Cache().end()) {
      hit = found->data;
      auto entry = std::move(*found);
      Cache().erase(found);
      Cache().push_front(std::move(entry));
    }
  }
  if (!hit.peaks.empty()) {
    if (update) update(hit);
    return hit;
  }
  auto const decoder = CreateDecoderFor(Widen(track.path));
  if (!decoder->open(Widen(track.path), 8000)) return {};
  ExportEnvelope envelope;
  envelope.peaks.resize(8192);
  envelope.energy.resize(8192);
  std::vector<double> squares(8192);
  std::vector<uint64_t> counts(8192);
  std::vector<float> buffer(8192);
  uint64_t at = 0;
  double const frames = track.durationSec * 8000;
  auto next = std::chrono::steady_clock::now();
  auto const publish = [&] {
    for (size_t i = 0; i < counts.size(); ++i)
      envelope.energy[i] =
          counts[i] ? static_cast<float>(std::sqrt(squares[i] / static_cast<double>(counts[i])))
                    : 0;
    if (update) update(envelope);
  };
  while (!cancel.load()) {
    size_t const n = decoder->read(buffer.data(), buffer.size() / 2);
    if (decoder->readFailed()) throw std::runtime_error(Tr("Could not read the waveform audio."));
    if (n == 0u) break;
    for (size_t i = 0; i < n; ++i) {
      size_t const bin = std::min(envelope.peaks.size() - 1,
                                  static_cast<size_t>(static_cast<double>(at++) *
                                                      static_cast<double>(envelope.peaks.size()) /
                                                      static_cast<double>(frames)));
      squares[bin] += (static_cast<double>(buffer[i * 2]) * buffer[i * 2] +
                       static_cast<double>(buffer[i * 2 + 1]) * buffer[i * 2 + 1]) *
                      .5;
      ++counts[bin];
      envelope.peaks[bin] =
          std::max({envelope.peaks[bin], std::abs(buffer[i * 2]), std::abs(buffer[i * 2 + 1])});
    }
    auto const now = std::chrono::steady_clock::now();
    if (update && now >= next) {
      publish();
      next = now + std::chrono::milliseconds(80);
    }
  }
  if (cancel.load()) return {};
  publish();
  if (stamp == FileStamp::Of(path)) {
    std::scoped_lock const lock(CacheMutex());
    std::erase_if(Cache(), [&](auto const& entry) { return entry.path == track.path; });
    Cache().push_front(
        {.path = track.path, .stamp = stamp, .duration = track.durationSec, .data = envelope});
    if (Cache().size() > 8) Cache().pop_back();
  }
  return envelope;
}
}  // namespace vw
