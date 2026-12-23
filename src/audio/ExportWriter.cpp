// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/ExportWriter.h"

#include "util/File.h"
#include "util/I18n.h"

#include <FLAC/stream_encoder.h>
#include <lame.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace vw::export_detail {
namespace {
void Require(bool ok) {
  if (!ok) throw std::runtime_error(Tr("Could not encode or write the exported audio."));
}
}  // namespace
struct Writer::Impl {
  Impl() = default;
  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;
  Impl(Impl&&) = delete;
  Impl& operator=(Impl&&) = delete;
  UniqueFile file;
  lame_t lame = nullptr;
  FLAC__StreamEncoder* flac = nullptr;
  ExportOptions options;
  uint32_t rate = 0;
  int channels = 2;
  uint64_t bytes = 0, clipped = 0;
  uint32_t ditherSeed = 0x74b91a63;
  double uniform() {
    ditherSeed ^= ditherSeed << 13U;
    ditherSeed ^= ditherSeed >> 17U;
    ditherSeed ^= ditherSeed << 5U;
    return static_cast<double>(ditherSeed) / 4294967296.0;
  }
  std::vector<float> samples;
  std::vector<int32_t> integers;
  std::vector<unsigned char> encoded;
  ~Impl() {
    if (lame != nullptr) lame_close(lame);
    if (flac != nullptr) FLAC__stream_encoder_delete(flac);
  }
  void put(const void* data, size_t count) {
    Require(std::fwrite(data, 1, count, file.get()) == count);
    bytes += count;
  }
  static FLAC__StreamEncoderWriteStatus flacWrite(const FLAC__StreamEncoder*,
                                                  const FLAC__byte data[], size_t count, uint32_t,
                                                  uint32_t, void* client) {
    auto const* self = static_cast<Impl*>(client);
    return std::fwrite(data, 1, count, self->file.get()) == count
               ? FLAC__STREAM_ENCODER_WRITE_STATUS_OK
               : FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
  }
  static FLAC__StreamEncoderSeekStatus flacSeek(const FLAC__StreamEncoder*, FLAC__uint64 offset,
                                                void* client) {
    return _fseeki64(static_cast<Impl*>(client)->file.get(), static_cast<int64_t>(offset),
                     SEEK_SET) == 0
               ? FLAC__STREAM_ENCODER_SEEK_STATUS_OK
               : FLAC__STREAM_ENCODER_SEEK_STATUS_ERROR;
  }
  static FLAC__StreamEncoderTellStatus flacTell(const FLAC__StreamEncoder*, FLAC__uint64* offset,
                                                void* client) {
    auto const at = _ftelli64(static_cast<Impl*>(client)->file.get());
    if (at < 0) return FLAC__STREAM_ENCODER_TELL_STATUS_ERROR;
    *offset = static_cast<uint64_t>(at);
    return FLAC__STREAM_ENCODER_TELL_STATUS_OK;
  }
  void waveHeader(uint32_t size) {
    std::array<unsigned char, 44> h{};
    auto const text = [&](size_t at, const char* s) {
      for (size_t i = 0; i < 4; ++i)
        h[at + i] = static_cast<unsigned char>(s[i]);
    };
    auto const le = [&](size_t at, uint32_t value, int n) {
      for (int i = 0; i < n; ++i)
        h[at + static_cast<size_t>(i)] =
            static_cast<unsigned char>(value >> static_cast<uint32_t>(i * 8));
    };
    text(0, "RIFF");
    le(4, size + 36, 4);
    text(8, "WAVE");
    text(12, "fmt ");
    le(16, 16, 4);
    le(20, 1, 2);
    le(22, static_cast<uint32_t>(channels), 2);
    le(24, rate, 4);
    auto const block = static_cast<uint32_t>(channels * options.bits / 8);
    le(28, rate * block, 4);
    le(32, block, 2);
    le(34, static_cast<uint32_t>(options.bits), 2);
    text(36, "data");
    le(40, size, 4);
    Require(_fseeki64(file.get(), 0, SEEK_SET) == 0);
    put(h.data(), h.size());
  }
};
Writer::Writer(const ExportOptions& options, const std::filesystem::path& temporary)
    : m(std::make_unique<Impl>()) {
  m->options = options;
  m->rate = ExportSampleRate(options);
  m->channels = options.source.channels == 1 ? 1 : 2;
  m->file = std::move(OpenFile(temporary, L"w+b").file);
  Require(m->file != nullptr);
  if (options.format == ExportFormat::Mp3) {
    m->lame = lame_init();
    Require(m->lame != nullptr);
    Require(lame_set_num_channels(m->lame, m->channels) == 0);
    Require(lame_set_in_samplerate(m->lame, static_cast<int>(m->rate)) == 0);
    Require(lame_set_out_samplerate(m->lame, static_cast<int>(m->rate)) == 0);
    Require(lame_set_quality(m->lame, 2) == 0);
    lame_set_write_id3tag_automatic(m->lame, 0);
    if (options.mp3Quality == 1) {
      Require(lame_set_VBR(m->lame, vbr_off) == 0);
      int highest = 320;  // lower sample rates allow only lower bit rates
      if (m->rate < 16000)
        highest = 64;
      else if (m->rate < 32000)
        highest = 160;
      Require(lame_set_brate(m->lame, std::clamp(options.mp3Bitrate, 8, highest)) == 0);
    } else {
      Require(lame_set_VBR(m->lame, vbr_mtrh) == 0);
      Require(lame_set_VBR_quality(m->lame, options.mp3Quality == 2 ? 5.0f : 2.0f) == 0);
    }
    Require(lame_init_params(m->lame) == 0);
    m->encoded.resize(20000);
  } else {
    Require(options.bits == 8 || options.bits == 16 || options.bits == 24 || options.bits == 32);
    if (options.format == ExportFormat::Wave) {
      double const bytes = ExportDuration(options) * m->rate * m->channels * options.bits / 8;
      if (bytes > 4294967000.0) throw std::runtime_error(Tr("WAV exceeds 4 GiB. Choose FLAC."));
      m->waveHeader(0);
      m->bytes = 0;
    } else {
      m->flac = FLAC__stream_encoder_new();
      Require(m->flac != nullptr);
      Require(FLAC__stream_encoder_set_channels(m->flac, static_cast<uint32_t>(m->channels)) != 0);
      Require(FLAC__stream_encoder_set_sample_rate(m->flac, m->rate) != 0);
      Require(FLAC__stream_encoder_set_bits_per_sample(m->flac,
                                                       static_cast<uint32_t>(options.bits)) != 0);
      Require(FLAC__stream_encoder_set_compression_level(m->flac, 5) != 0);
      Require(FLAC__stream_encoder_set_verify(m->flac, 1) != 0);
      Require(FLAC__stream_encoder_init_stream(m->flac, Impl::flacWrite, Impl::flacSeek,
                                               Impl::flacTell, nullptr,
                                               m.get()) == FLAC__STREAM_ENCODER_INIT_STATUS_OK);
    }
  }
}
Writer::~Writer() = default;
uint64_t Writer::clipped() const {
  return m->clipped;
}
void Writer::write(std::span<const float> stereo, float gain) {
  size_t const frames = stereo.size() / 2;
  m->samples.resize(frames * static_cast<size_t>(m->channels));
  for (size_t i = 0; i < m->samples.size(); ++i) {
    float x = m->channels == 1 ? (stereo[i * 2] + stereo[i * 2 + 1]) * .5f : stereo[i];
    x *= gain;
    if (!std::isfinite(x))
      throw std::runtime_error(Tr("Audio processing produced an invalid sample."));
    if (std::abs(x) > 1) ++m->clipped;
    m->samples[i] = std::clamp(x, -1.0f, 1.0f);
  }
  if (m->lame != nullptr) {
    int const n = m->channels == 2
                      ? lame_encode_buffer_interleaved_ieee_float(
                            m->lame, m->samples.data(), static_cast<int>(frames), m->encoded.data(),
                            static_cast<int>(m->encoded.size()))
                      : lame_encode_buffer_ieee_float(m->lame, m->samples.data(), m->samples.data(),
                                                      static_cast<int>(frames), m->encoded.data(),
                                                      static_cast<int>(m->encoded.size()));
    Require(n >= 0);
    m->put(m->encoded.data(), static_cast<size_t>(n));
    return;
  }
  int const bits = m->options.bits;
  auto const scale = static_cast<double>(uint32_t{1} << static_cast<uint32_t>(bits - 1));
  m->integers.resize(m->samples.size());
  for (size_t i = 0; i < m->samples.size(); ++i) {
    double const noise = bits == 16 ? m->uniform() - m->uniform() : 0;
    m->integers[i] = static_cast<int32_t>(
        std::clamp(std::round(m->samples[i] * scale + noise), -scale, scale - 1));
  }
  if (m->flac != nullptr) {
    Require(FLAC__stream_encoder_process_interleaved(m->flac, m->integers.data(),
                                                     static_cast<uint32_t>(frames)) != 0);
  } else {
    m->encoded.resize(m->integers.size() * static_cast<size_t>(bits / 8));
    size_t at = 0;
    for (auto const x : m->integers)
      for (int b = 0; b < bits / 8; ++b)
        m->encoded[at++] = static_cast<unsigned char>(
            static_cast<uint32_t>(bits == 8 ? x + 128 : x) >> static_cast<uint32_t>(8 * b));
    m->put(m->encoded.data(), m->encoded.size());
  }
}
void Writer::finish() {
  if (m->lame != nullptr) {
    int const n =
        lame_encode_flush(m->lame, m->encoded.data(), static_cast<int>(m->encoded.size()));
    Require(n >= 0);
    m->put(m->encoded.data(), static_cast<size_t>(n));
    size_t const tag = lame_get_lametag_frame(m->lame, m->encoded.data(), m->encoded.size());
    Require(tag <= m->encoded.size());
    if (tag != 0u) {
      Require(_fseeki64(m->file.get(), 0, SEEK_SET) == 0);
      m->put(m->encoded.data(), tag);
    }
  } else if (m->flac != nullptr)
    Require(FLAC__stream_encoder_finish(m->flac) != 0);
  else
    m->waveHeader(static_cast<uint32_t>(m->bytes));
  Require(std::fflush(m->file.get()) == 0);
  Require(std::fclose(m->file.release()) == 0);
}
}  // namespace vw::export_detail
