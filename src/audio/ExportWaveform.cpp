// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/Decoder.h"
#include "audio/ExportAudio.h"
#include "util/Apartment.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <mutex>

namespace vw {
namespace {
struct CachedEnvelope {
  std::string path;
  uintmax_t size;
  std::filesystem::file_time_type modified;
  double duration;
  ExportEnvelope data;
};
std::mutex cacheMutex;
std::deque<CachedEnvelope> cache;  // Eight envelopes, about 512 KiB total.
}
ExportEnvelope ReadExportWaveform(const Track& track, const std::atomic<bool>& cancel,
                                  const ExportEnvelopeUpdate& update) {
  const ComApartment apartment;
  if (!CanExportAudio(track) || track.durationSec <= 0 || cancel.load()) return {};
  auto const path = PathFromUtf8(track.path);
  auto const modified = std::filesystem::last_write_time(path);
  auto const size = std::filesystem::file_size(path);
  ExportEnvelope hit;
  {
    std::scoped_lock lock(cacheMutex);
    auto found = std::ranges::find_if(cache, [&](auto const& entry) {
      return entry.path == track.path && entry.size == size && entry.modified == modified &&
             entry.duration == track.durationSec;
    });
    if (found != cache.end()) {
      hit = found->data;
      auto entry = std::move(*found);
      cache.erase(found);
      cache.push_front(std::move(entry));
    }
  }
  if (!hit.peaks.empty()) {
    if (update) update(hit);
    return hit;
  }
  auto decoder = CreateDecoderFor(Widen(track.path));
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
  auto publish = [&] {
    for (size_t i = 0; i < counts.size(); ++i)
      envelope.energy[i] = counts[i] ? static_cast<float>(std::sqrt(squares[i] / counts[i])) : 0;
    if (update) update(envelope);
  };
  while (!cancel.load()) {
    size_t const n = decoder->read(buffer.data(), buffer.size() / 2);
    if (decoder->readFailed()) throw std::runtime_error(Tr("Could not read the waveform audio."));
    if (!n) break;
    for (size_t i = 0; i < n; ++i) {
      size_t const bin = std::min(envelope.peaks.size() - 1,
          static_cast<size_t>(static_cast<double>(at++) * envelope.peaks.size() / frames));
      squares[bin] += (double(buffer[i * 2]) * buffer[i * 2] +
                       double(buffer[i * 2 + 1]) * buffer[i * 2 + 1]) * .5;
      ++counts[bin];
      envelope.peaks[bin] = std::max(envelope.peaks[bin],
          std::max(std::abs(buffer[i * 2]), std::abs(buffer[i * 2 + 1])));
    }
    auto const now = std::chrono::steady_clock::now();
    if (update && now >= next) {
      publish();
      next = now + std::chrono::milliseconds(80);
    }
  }
  if (cancel.load()) return {};
  publish();
  if (size == std::filesystem::file_size(path) &&
      modified == std::filesystem::last_write_time(path)) {
    std::scoped_lock lock(cacheMutex);
    std::erase_if(cache, [&](auto const& entry) { return entry.path == track.path; });
    cache.push_front({track.path, size, modified, track.durationSec, envelope});
    if (cache.size() > 8) cache.pop_back();
  }
  return envelope;
}
}  // namespace vw
