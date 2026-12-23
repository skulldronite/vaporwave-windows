// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/Decoder.h"
#include "audio/ExportAudio.h"
#include "audio/ExportProtection.h"
#include "audio/ProcessingFrames.h"
#include "library/TagReader.h"
#include "signalsmith-stretch.h"
#include "util/Apartment.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace vw {
bool CanExportAudio(const Track& track) {
  auto ext = PathFromUtf8(track.path).extension().wstring();
  std::ranges::transform(ext, ext.begin(),
                         [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
  if (EqualsNoCase(track.format, "AAC") || EqualsNoCase(track.format, "ALAC") ||
      EqualsNoCase(track.format, "M4A"))
    return false;
  return ext == L".mp3" || ext == L".flac" || ext == L".wav" || ext == L".ogg" || ext == L".oga" ||
         ext == L".wma";
}
uint32_t ExportSampleRate(const ExportOptions& options) {
  int rate = options.source.sampleRate > 0 ? options.source.sampleRate : 48000;
  if (options.format == ExportFormat::Mp3 && rate != 8000 && rate != 11025 && rate != 12000 &&
      rate != 16000 && rate != 22050 && rate != 24000 && rate != 32000 && rate != 44100 &&
      rate != 48000)
    rate = rate % 44100 == 0 ? 44100 : 48000;
  return static_cast<uint32_t>(rate);
}
double ExportDuration(const ExportOptions& options) {
  return (options.end - options.start) / options.speed;
}
namespace {
void Check(const ExportOptions& o) {
  if (!CanExportAudio(o.source)) throw std::runtime_error(Tr("This format cannot be exported."));
  if (!std::isfinite(o.speed) || !std::isfinite(o.pitch) || o.speed < .5f || o.speed > 2 ||
      o.pitch < .5f || o.pitch > 1.5f || !std::isfinite(o.start) || !std::isfinite(o.end) ||
      o.start < 0 || o.end <= o.start || o.end > o.source.durationSec + .01 ||
      (o.source.channels != 1 && o.source.channels != 2))
    throw std::runtime_error(Tr("Check the trim range, channel count, speed and pitch."));
}
class Input {
 public:
  explicit Input(const ExportOptions& o, ExportProgress& progress)
      : decoder(CreateDecoderFor(Widen(o.source.path))) {
    auto const rate = ExportSampleRate(o);
    if (!decoder->open(Widen(o.source.path), rate))
      throw std::runtime_error(Tr("Could not open the source audio."));
    auto const begin = static_cast<uint64_t>(std::llround(o.start * rate));
    auto end = static_cast<uint64_t>(std::llround(o.end * rate));
    if (EqualsNoCase(o.source.format, "MP3") ||
        EqualsNoCase(PathFromUtf8(o.source.path).extension().string(), ".mp3")) {
      // MP3 tag duration includes codec frames/delay and may be an estimate. Even
      // decoder length queries can disagree with actual reads. Count using the
      // exact read/seek path, bounded memory, then reopen for the render pass.
      if (!decoder->seek(0)) throw std::runtime_error(Tr("Could not seek to the source start."));
      std::array<float, 8192> scan{};
      uint64_t playable = 0;
      while (!progress.cancel.load()) {
        size_t const n = decoder->read(scan.data(), scan.size() / 2);
        if (decoder->readFailed()) throw std::runtime_error(Tr("Could not read the source audio."));
        if (n == 0u) break;
        playable += n;
      }
      if (progress.cancel.load()) {
        remaining = 0;
        return;
      }
      bool const fullEnd = std::abs(o.end - o.source.durationSec) <= .001;
      if (fullEnd)
        end = playable;
      else if (end > playable)
        throw std::runtime_error(Tr("The trim end is beyond the playable audio."));
      if (begin >= end)
        throw std::runtime_error(Tr("The trim start is beyond the playable audio."));
      decoder = CreateDecoderFor(Widen(o.source.path));
      if (!decoder->open(Widen(o.source.path), rate))
        throw std::runtime_error(Tr("Could not reopen the source audio."));
    }
    if ((decoder->totalFrames() != 0u) && end > decoder->totalFrames() + 2)
      throw std::runtime_error(Tr("The source duration changed. Reopen Export Audio."));
    if (!decoder->seek(begin)) throw std::runtime_error(Tr("Could not seek to the trim start."));
    remaining = end - begin;
  }
  void read(size_t count, std::vector<float>& left, std::vector<float>& right) {
    left.assign(count, 0);
    right.assign(count, 0);
    auto const want = static_cast<size_t>(std::min<uint64_t>(count, remaining));
    buffer.resize(want * 2);
    size_t done = 0;
    while (done < want) {
      auto const n = decoder->read(buffer.data() + done * 2, want - done);
      if (n == 0u)
        throw std::runtime_error(Tr("The source audio ended unexpectedly or could not be read."));
      if (decoder->readFailed()) throw std::runtime_error(Tr("Could not read the source audio."));
      done += n;
    }
    remaining -= want;
    for (size_t i = 0; i < want; ++i) {
      left[i] = buffer[i * 2];
      right[i] = buffer[i * 2 + 1];
    }
  }
  uint64_t remaining = 0;

 private:
  std::unique_ptr<IDecoder> decoder;
  std::vector<float> buffer;
};
}  // namespace
void RenderExport(const ExportOptions& options, ExportProgress& progress, const ExportSink& sink,
                  size_t processingBlockFrames) {
  const ComApartment apartment;
  Check(options);
  if ((processingBlockFrames == 0u) || processingBlockFrames > 1024)
    throw std::runtime_error(Tr("Invalid processing block size."));
  Input input(options, progress);
  if (progress.cancel.load()) return;
  auto const total =
      static_cast<uint64_t>(std::llround(static_cast<double>(input.remaining) / options.speed));
  if (total == 0u) throw std::runtime_error(Tr("The selected region is too short."));
  std::vector<float> left, right, outL, outR, interleaved;
  export_detail::ProtectedSink protectedSink(options, sink);
  uint64_t emitted = 0;
  auto const emit = [&](size_t n) {
    interleaved.resize(n * 2);
    for (size_t i = 0; i < n; ++i) {
      interleaved[i * 2] = outL[i];
      interleaved[i * 2 + 1] = outR[i];
    }
    if (!progress.cancel.load()) protectedSink.push(interleaved);
    emitted += n;
    progress.fraction.store(
        static_cast<float>(static_cast<double>(emitted) / static_cast<double>(total)));
  };
  if (options.speed == 1 && options.pitch == 1) {
    while ((input.remaining != 0u) && !progress.cancel.load()) {
      auto const n =
          static_cast<size_t>(std::min<uint64_t>(processingBlockFrames, input.remaining));
      input.read(n, outL, outR);
      emit(n);
    }
    if (!progress.cancel.load()) protectedSink.finish();
    return;
  }
  signalsmith::stretch::SignalsmithStretch<float> stretch;
  stretch.presetDefault(2, static_cast<float>(ExportSampleRate(options)), true);
  stretch.setTransposeFactor(options.pitch);
  int const prime = stretch.outputSeekLength(options.speed);
  input.read(static_cast<size_t>(prime), left, right);
  float* in[2] = {left.data(), right.data()};
  stretch.outputSeek(in, prime);
  uint64_t const body = std::min(
      total,
      static_cast<uint64_t>(std::llround(static_cast<double>(input.remaining) / options.speed)));
  double carry = 0;
  while (emitted < body && !progress.cancel.load()) {
    size_t const n = static_cast<size_t>(std::min<uint64_t>(processingBlockFrames, body - emitted));
    auto const need = static_cast<size_t>(
        std::min<uint64_t>(input.remaining, ProcessingFrames(n, options.speed, carry)));
    input.read(need, left, right);
    outL.resize(n);
    outR.resize(n);
    float* ip[2] = {left.data(), right.data()};
    float* op[2] = {outL.data(), outR.data()};
    stretch.process(ip, static_cast<int>(need), op, static_cast<int>(n));
    emit(n);
  }
  if (!progress.cancel.load() && emitted < total) {
    auto const tail = static_cast<size_t>(total - emitted);
    outL.resize(tail);
    outR.resize(tail);
    float* op[2] = {outL.data(), outR.data()};
    stretch.flush(op, static_cast<int>(tail), options.speed);
    emit(tail);
  }
  if (!progress.cancel.load()) protectedSink.finish();
}
}  // namespace vw
