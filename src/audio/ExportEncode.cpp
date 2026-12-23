// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/Decoder.h"
#include "audio/ExportWriter.h"
#include "audio/Mp3Correction.h"
#include "audio/TruePeak.h"
#include "util/I18n.h"
#include "util/Log.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace vw::export_detail {
namespace {
std::vector<float> DecodedPeaks(const std::filesystem::path& path, uint32_t rate, uint64_t frames,
                                ExportProgress const& progress) {
  auto const decoder = CreateDecoderFor(path.wstring());
  if (!decoder->open(path.wstring(), rate) || !decoder->seek(0))
    throw std::runtime_error(Tr("Could not verify the encoded MP3 copy."));
  std::vector<float> peaks(static_cast<size_t>(frames / Mp3Correction::stride + 2));
  std::array<float, 8192> samples{};
  TruePeakMeter meter;
  uint64_t position = 0;
  auto const measure = [&](float left, float right) {
    float const sample = std::max(std::abs(left), std::abs(right));
    float const peak = meter.process(left, right);
    uint64_t const aligned = position > TruePeakMeter::delay ? position - TruePeakMeter::delay : 0;
    auto const bin = static_cast<size_t>(aligned / Mp3Correction::stride);
    if (bin < peaks.size()) peaks[bin] = std::max(peaks[bin], peak);
    auto const direct = static_cast<size_t>(position / Mp3Correction::stride);
    if (direct < peaks.size()) peaks[direct] = std::max(peaks[direct], sample);
    ++position;
  };
  while (!progress.cancel.load()) {
    size_t const n = decoder->read(samples.data(), samples.size() / 2);
    if (decoder->readFailed())
      throw std::runtime_error(Tr("Could not verify the encoded MP3 copy."));
    if (n == 0u) break;
    for (size_t i = 0; i < n * 2; i += 2) {
      if (!std::isfinite(samples[i]) || !std::isfinite(samples[i + 1]))
        throw std::runtime_error(Tr("Invalid encoded audio sample."));
      measure(samples[i], samples[i + 1]);
    }
  }
  if (progress.cancel.load()) return peaks;
  // Our decoder removes the LAME tag's encoder delay and padding. Never guess
  // an offset when verification has a different length from the original PCM.
  if (position != frames)
    throw std::runtime_error(Tr("MP3 verification could not align encoder padding."));
  for (uint32_t i = 0; i < TruePeakMeter::taps; ++i)
    measure(0, 0);
  return peaks;
}
}  // namespace
ExportResult EncodeCopy(const ExportOptions& options, const std::filesystem::path& temporary,
                        ExportProgress& progress) {
  ExportResult result;
  bool const verify = options.format == ExportFormat::Mp3;
  Mp3Correction correction;
  uint64_t expectedFrames = 0;
  for (int attempt = 0; attempt < 6; ++attempt) {
    progress.checkingPeaks.store(false);
    uint64_t position = 0;
    double originalEnergy = 0, correctedEnergy = 0;
    {
      Writer writer(options, temporary);
      std::vector<float> adjusted;
      // Each attempt starts with the original processed PCM, never a decoded MP3.
      RenderExport(options, progress, [&](std::span<const float> samples) {
        adjusted.assign(samples.begin(), samples.end());
        for (size_t i = 0; i < adjusted.size(); i += 2) {
          float const gain = correction.gain(position++);
          for (size_t c = 0; c < 2; ++c) {
            double const x = samples[i + c];
            originalEnergy += x * x;
            adjusted[i + c] *= gain;
            correctedEnergy += static_cast<double>(adjusted[i + c]) * adjusted[i + c];
          }
        }
        writer.write(adjusted);
      });
      if (progress.cancel.load()) {
        result.cancelled = true;
        return result;
      }
      writer.finish();
      result.clippedSamples = writer.clipped();
    }
    result.encodingAttempts = attempt + 1;
    if (!verify) return result;
    if (attempt == 0) {
      expectedFrames = position;
      correction.prepare(position, ExportSampleRate(options));
    }
    if (position != expectedFrames)
      throw std::runtime_error(Tr("The source changed during MP3 export."));
    result.levelChangeDb =
        originalEnergy > 0 && correctedEnergy > 0
            ? static_cast<float>(10 * std::log10(correctedEnergy / originalEnergy))
            : 0;
    // Refuse a result whose accumulated local corrections become a volume change.
    if (result.levelChangeDb < -.25f) throw Mp3ProtectionError();
    progress.checkingPeaks.store(true);
    auto const peaks = DecodedPeaks(temporary, ExportSampleRate(options), position, progress);
    if (progress.cancel.load()) {
      result.cancelled = true;
      return result;
    }
    if (!correction.add(peaks)) {
      Log("MP3 peak verification: attempts={}, corrected fraction={}, minimum gain={}, level dB={}",
          result.encodingAttempts, result.correctedFraction, result.minimumLocalGain,
          result.levelChangeDb);
      return result;
    }
    result.correctedFraction = correction.affectedFraction();
    result.minimumLocalGain = correction.minimumGain();
    if (result.minimumLocalGain < .707946f || result.correctedFraction > .5f)
      throw Mp3ProtectionError();
  }
  throw Mp3ProtectionError();
}
}  // namespace vw::export_detail
