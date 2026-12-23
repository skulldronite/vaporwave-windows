// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/AudioProtection.h"
#include "library/Track.h"
#include "util/I18n.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace vw {
enum class ExportFormat : uint8_t { Flac, Wave, Mp3 };
enum class ExportVariant : uint8_t { Automatic, Slowed, SpedUp, Custom };
struct ExportOptions {
  Track source;
  std::filesystem::path destination;
  ExportFormat format = ExportFormat::Flac;
  float speed = 1, pitch = 1;
  ExportVariant variant = ExportVariant::Automatic;
  std::optional<std::string> title;  // Metadata title, independent of the destination name.
  ProtectionSettings protection;
  double start = 0, end = 0;
  int mp3Quality = 0;  // 0: VBR V2, 1: CBR 320, 2: VBR V5
  int mp3Bitrate = 320;
  int bits = 24;  // WAV/FLAC: 16 or 24
};
struct ExportProgress {
  std::atomic<bool> cancel{false};
  std::atomic<bool> checkingPeaks{false};
  std::atomic<float> fraction{0};
};
struct ExportResult {
  std::filesystem::path path;
  bool cancelled = false;
  uint64_t clippedSamples = 0;
  float encodingGain = 1;  // Kept at unity; MP3 correction is local, never whole-track gain.
  float correctedFraction = 0, minimumLocalGain = 1, levelChangeDb = 0;
  int encodingAttempts = 0;
};
class Mp3ProtectionError : public std::runtime_error {
 public:
  Mp3ProtectionError()
      : std::runtime_error(
            Tr("This MP3 needs more peak correction than the transparent export limit allows. "
               "Save as FLAC to keep your processed audio, or return to editing.")) {}
};
bool CanExportAudio(const Track& track);
uint32_t ExportSampleRate(const ExportOptions& options);
double ExportDuration(const ExportOptions& options);
// Streams stereo floating-point PCM, with compensated processor latency and exact trim length.
using ExportSink = std::function<void(std::span<const float>)>;
// The optional block size permits comparison against a device's DSP call boundaries.
void RenderExport(const ExportOptions& options, ExportProgress& progress, const ExportSink& sink,
                  size_t processingBlockFrames = 1024);
ExportResult SaveAudioCopy(const ExportOptions& options, ExportProgress& progress);
struct ExportEnvelope {
  std::vector<float> peaks, energy;
};
using ExportEnvelopeUpdate = std::function<void(const ExportEnvelope&)>;
ExportEnvelope ReadExportWaveform(const Track& track, const std::atomic<bool>& cancel,
                                  const ExportEnvelopeUpdate& update = {});
}  // namespace vw
