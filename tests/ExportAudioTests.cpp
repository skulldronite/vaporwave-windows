// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "MediaFixtures.h"
#include "TestSupport.h"
#include "audio/Decoder.h"
#include "audio/ExportAudio.h"
#include "audio/ExportNaming.h"
#include "library/TagReader.h"
#include "library/TrackEditor.h"
#include "util/Text.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace vw::tests {
namespace {
Track Tone() {
  Bytes bytes;
  AppendText(bytes, "RIFF");
  AppendLe32(bytes, 36 + 48000 * 4);
  AppendText(bytes, "WAVEfmt ");
  AppendLe32(bytes, 16);
  bytes.insert(bytes.end(), {1, 0, 2, 0});
  AppendLe32(bytes, 48000);
  AppendLe32(bytes, 192000);
  bytes.insert(bytes.end(), {4, 0, 16, 0});
  AppendText(bytes, "data");
  AppendLe32(bytes, 48000 * 4);
  for (int i = 0; i < 48000; ++i) {
    auto const value =
        static_cast<int16_t>(std::sin(i * 440.0 * 2 * std::numbers::pi / 48000) * 12000);
    for (int c = 0; c < 2; ++c) {
      bytes.push_back(static_cast<uint8_t>(value));
      bytes.push_back(
          static_cast<uint8_t>(static_cast<uint32_t>(static_cast<uint16_t>(value)) >> 8U));
    }
  }
  auto const path = TestPath("export-tone.wav");
  WriteBytes(path, bytes);
  Track t;
  Check(ReadTrackInfo(path, t), "read export fixture");
  return t;
}
ExportOptions Options(const Track& track, const char* name, ExportFormat format) {
  ExportOptions o;
  o.source = track;
  o.destination = TestPath(name);
  o.format = format;
  o.end = track.durationSec;
  return o;
}
void NamingAndTitles() {
  auto o = Options(Tone(), "named.flac", ExportFormat::Flac);
  TrackEdit edit;
  edit.fields[0] = "Devil Eyes";
  auto const prepared = PrepareTrackEdit(ReadEditableTrack(PathFromUtf8(o.source.path)), edit);
  std::string error;
  Check(prepared->commit(error), error);
  Check(ReadTrackInfo(PathFromUtf8(o.source.path), o.source), "read named source tags");
  Check(!HasExportEdits(o) && ExportFilename(o) == L"Devil Eyes.flac",
        "unedited conversion keeps its name");
  struct Example {
    float speed, pitch;
    const char* title;
    const wchar_t* file;
  };
  for (auto const example :
       {Example{.speed = .85f, .pitch = .85f, .title = "Slowed", .file = L"Slowed"},
        Example{.speed = 1.2f, .pitch = 1.05f, .title = "Sped-up", .file = L"Sped Up"},
        Example{.speed = 1.25f, .pitch = .75f, .title = "Custom", .file = L"Custom"},
        Example{.speed = 1, .pitch = .95f, .title = "Custom", .file = L"Custom"}}) {
    o.speed = example.speed;
    o.pitch = example.pitch;
    Check(HasExportEdits(o), "effects are real edits");
    Check(ExportTitle(o) == std::string("Devil Eyes (") + example.title + ")",
          "metadata uses parenthesized variant");
    Check(ExportFilename(o) == std::wstring(L"Devil Eyes - ") + example.file + L".flac",
          "filename uses selected extension and readable variant");
  }
  o.variant = ExportVariant::Slowed;
  o.speed = 1.1f;
  o.pitch = .8f;
  Check(ExportTitle(o) == "Devil Eyes (Slowed)", "named user preset retains its identity");
  for (auto const format : {ExportFormat::Flac, ExportFormat::Wave, ExportFormat::Mp3}) {
    o.format = format;
    o.destination = TestPath("named").replace_extension(ExportExtension(format));
    ExportProgress progress;
    auto const saved = SaveAudioCopy(o, progress);
    Track track;
    Check(ReadTrackInfo(saved.path, track), "read named output");
    Check(track.title == "Devil Eyes (Slowed)", "export writes the new metadata title");
    o.title = "22 \xE2\x99\xAB (My Mix)";
    auto const expectedFile = ExportFilename(o);
    o.destination = TestPath("custom-title").replace_extension(ExportExtension(format));
    auto const custom = SaveAudioCopy(o, progress);
    Check(ReadTrackInfo(custom.path, track) && track.title == *o.title,
          "all export encoders preserve the chosen UTF-8 metadata title");
    Check(ExportFilename(o) == expectedFile,
          "metadata title never replaces the separately suggested filename");
    o.title.reset();
  }
  o.format = ExportFormat::Flac;
  o.speed = o.pitch = 1;
  o.start = .2;
  Check(ExportTitle(o) == "Devil Eyes" && ExportFilename(o) == L"Devil Eyes - Trimmed.flac",
        "trim alone does not mislabel metadata as a playback effect");
}
void MeasuredEnvelope() {
  auto const track = Tone();
  std::atomic<bool> cancel{false};
  std::atomic<size_t> updates = 0;
  bool partial = false;
  auto const progress = [&](const ExportEnvelope& frame) {
    if (updates++ == 0)
      partial = std::ranges::any_of(frame.peaks, [](float x) { return x > .1f; }) &&
                frame.peaks.back() == 0;
  };
  auto data = ReadExportWaveform(track, cancel, progress);
  Check(updates.load() >= 2 && partial, "real partial audio arrives before the full waveform");
  Check(data.peaks.size() == 8192 && data.energy.size() == data.peaks.size(),
        "bounded peak and RMS envelopes share source-time bins");
  size_t populated = 0;
  for (size_t i = 0; i < data.peaks.size(); ++i) {
    Check(std::isfinite(data.energy[i]) && data.energy[i] >= 0 &&
              data.energy[i] <= data.peaks[i] + 1e-6f,
          "RMS never exceeds measured peak");
    if (data.peaks[i] > .1f) ++populated;
  }
  Check(populated > 1000, "decoded waveform contains actual source audio");
  updates = 0;
  auto const cached = ReadExportWaveform(track, cancel, progress);
  Check(updates.load() == 1 && cached.peaks == data.peaks && cached.energy == data.energy,
        "unchanged source reuses the complete measured envelope");
  auto const path = PathFromUtf8(track.path);
  auto const modified = std::filesystem::last_write_time(path);
  std::filesystem::last_write_time(path, modified + std::chrono::seconds(2));
  updates = 0;
  partial = false;
  auto const refreshed = ReadExportWaveform(track, cancel, progress);
  Check(updates.load() >= 2 && partial && refreshed.energy == data.energy,
        "changed source timestamp invalidates the waveform cache");
  cancel.store(true);
  updates = 0;
  auto stopped = ReadExportWaveform(track, cancel, progress);
  Check(stopped.peaks.empty() && updates.load() == 0, "cancelled cache reads publish nothing");
  Check(std::ranges::all_of(stopped.energy, [](float x) { return x == 0; }),
        "waveform cancellation stops decoding");
}
void Eligibility() {
  auto t = Tone();
  Check(CanExportAudio(t), "WAV is eligible");
  for (auto const* ext : {".m4a", ".aac", ".alac", ".mp4", ".m4b"}) {
    t.path = std::string("C:/audio") + ext;
    Check(!CanExportAudio(t), "excluded input hidden");
  }
  t = Tone();
  t.format = "ALAC";
  Check(!CanExportAudio(t), "codec exclusion independent of extension");
}
void ExactTrimAndPitch() {
  auto o = Options(Tone(), "unused.wav", ExportFormat::Wave);
  o.start = .2;
  o.end = .8;
  ExportProgress progress;
  std::vector<float> result;
  RenderExport(o, progress, [&](std::span<const float> block) {
    result.insert(result.end(), block.begin(), block.end());
  });
  Check(result.size() == static_cast<size_t>(28800 * 2), "sample-exact normal trim");
  auto const decoder = CreateDecoderFor(Widen(o.source.path));
  Check(decoder->open(Widen(o.source.path), 48000) && decoder->seek(9600), "reference seek");
  std::vector<float> reference(result.size());
  Check(decoder->read(reference.data(), result.size() / 2) == result.size() / 2, "reference read");
  Check(reference == result, "normal export bypasses DSP, no shifted trim or missing boundary");
  result.clear();
  o.speed = .8f;
  o.pitch = 1.25f;
  RenderExport(o, progress, [&](std::span<const float> block) {
    result.insert(result.end(), block.begin(), block.end());
  });
  Check(result.size() == static_cast<size_t>(36000 * 2), "speed determines exact output duration");
  int crossings = 0;
  for (size_t i = 6001; i < 30000; ++i)
    if (result[(i - 1) * 2] <= 0 && result[i * 2] > 0) ++crossings;
  Near(crossings * 48000.0 / 24000, 550, 8);
  double energy = 0;
  for (float const x : result) {
    Check(std::isfinite(x), "finite processed samples");
    energy += x * x;
  }
  Check(energy > 10, "processed output not silent");
  // Very short selections must still produce audio, rather than Signalsmith::exact's silence.
  o.end = o.start + .02;
  result.clear();
  RenderExport(o, progress, [&](std::span<const float> block) {
    result.insert(result.end(), block.begin(), block.end());
  });
  Check(result.size() == static_cast<size_t>(1200 * 2),
        "short processed trim retains exact duration");
  energy = std::accumulate(result.begin(), result.end(), 0.0,
                           [](double sum, float x) { return sum + (x * x); });
  Check(energy > .01, "short processed selection retains audible energy");
}
void OutputsAndProtection() {
  auto t = Tone();
  TrackEdit edit;
  edit.fields[0] = "Export Test Title";
  edit.fields[1] = "Export Test Artist";
  auto const prepared = PrepareTrackEdit(ReadEditableTrack(PathFromUtf8(t.path)), edit);
  std::string editError;
  Check(prepared->commit(editError), editError);
  Check(ReadTrackInfo(PathFromUtf8(t.path), t), "read source tags");
  auto const original = ReadText(PathFromUtf8(t.path));
  int index = 0;
  for (auto const format : {ExportFormat::Wave, ExportFormat::Flac, ExportFormat::Mp3}) {
    int const variants = format == ExportFormat::Mp3 ? 3 : 2;
    for (int quality = 0; quality < variants; ++quality) {
      auto const ext = std::filesystem::path(ExportExtension(format)).string();
      auto const name = "export-output-" + std::to_string(index++) + ext;
      auto o = Options(t, name.c_str(), format);
      o.mp3Quality = quality;
      o.bits = quality == 0 ? 16 : 24;
      o.start = .1;
      o.end = .9;
      ExportProgress progress;
      auto const saved = SaveAudioCopy(o, progress);
      Check(!saved.cancelled && std::filesystem::exists(saved.path), "new copy saved");
      Track output;
      Check(ReadTrackInfo(saved.path, output, true), "output readable metadata");
      Check(output.title == t.title && output.artist == t.artist,
            "title and artist preserved: format=" + ext + " title=" + output.title +
                " expected=" + t.title + " artist=" + output.artist + " expected=" + t.artist);
      auto const decoder = CreateDecoderFor(saved.path.wstring());
      Check(decoder->open(saved.path.wstring(), 48000), "output decodes");
      std::vector<float> buffer(2048);
      uint64_t frames = 0;
      double energy = 0;
      while (auto const n = decoder->read(buffer.data(), buffer.size() / 2)) {
        frames += n;
        energy = std::accumulate(buffer.begin(), buffer.begin() + static_cast<ptrdiff_t>(n * 2),
                                 energy, [](double sum, float x) { return sum + (x * x); });
      }
      Near(static_cast<double>(frames) / 48000, .8, format == ExportFormat::Mp3 ? .08 : .0001);
      Check(energy > 100, "encoded audio is non-silent");
      bool rejected = false;
      try {
        SaveAudioCopy(o, progress);
      } catch (const std::exception&) {
        rejected = true;
      }
      Check(rejected, "existing destination protected");
    }
  }
  Check(ReadText(PathFromUtf8(t.path)) == original, "original payload unchanged");
  auto o = Options(t, "cancelled-export.flac", ExportFormat::Flac);
  ExportProgress cancelled;
  cancelled.cancel.store(true);
  Check(SaveAudioCopy(o, cancelled).cancelled, "cancel reported");
  Check(!std::filesystem::exists(o.destination), "cancel never publishes partial copy");
  for (auto const& entry : std::filesystem::directory_iterator(o.destination.parent_path()))
    Check(!entry.path().filename().wstring().starts_with(L".vaporwave-export-"), "scratch removed");
  o.destination = PathFromUtf8(t.path);
  bool rejected = false;
  try {
    SaveAudioCopy(o, cancelled);
  } catch (const std::exception&) {
    rejected = true;
  }
  Check(rejected && ReadText(o.destination) == original, "original cannot be overwritten");
}
void Mp3PlayableDuration() {
  auto const source = Options(Tone(), "duration-source.mp3", ExportFormat::Mp3);
  ExportProgress encoding;
  auto const mp3 = SaveAudioCopy(source, encoding);
  Track track;
  Check(ReadTrackInfo(mp3.path, track), "read MP3 duration fixture");
  auto const decoder = CreateDecoderFor(mp3.path.wstring());
  Check(decoder->open(mp3.path.wstring(), 48000) && decoder->seek(0), "open MP3 reference");
  std::vector<float> buffer(8192);
  uint64_t playable = 0;
  while (auto const n = decoder->read(buffer.data(), buffer.size() / 2))
    playable += n;
  Check(playable > 0 && !decoder->readFailed(), "reference reaches clean MP3 EOF");
  // Force an overestimate larger than the real-world gapless mismatch. Full export
  // must use measured samples, not pad silence or discard the last partial block.
  track.durationSec = static_cast<double>(playable) / 48000 + .1;
  for (float const speed : {1.0f, .85f, 1.25f}) {
    auto o = Options(track, "unused.flac", ExportFormat::Flac);
    o.speed = speed;
    o.pitch = speed;
    ExportProgress progress;
    uint64_t output = 0;
    RenderExport(o, progress, [&](std::span<const float> data) { output += data.size() / 2; });
    Check(std::cmp_equal(output, std::llround(static_cast<double>(playable) / speed)),
          "normal, slowed and fast MP3 exports use actual playable sample count");
  }
  track.durationSec = static_cast<double>(playable) / 48000 - .1;
  auto o = Options(track, "duration-fixed.flac", ExportFormat::Flac);
  ExportProgress progress;
  auto const saved = SaveAudioCopy(o, progress);
  Track result;
  Check(ReadTrackInfo(saved.path, result), "read full MP3-to-FLAC copy");
  Near(result.durationSec, static_cast<double>(playable) / 48000, 1.0 / 48000);
  o.end = track.durationSec - .1;
  uint64_t trimmed = 0;
  RenderExport(o, progress, [&](std::span<const float> data) { trimmed += data.size() / 2; });
  Check(std::cmp_equal(trimmed, std::llround(o.end * 48000)),
        "explicit trim keeps its sample boundary");
  o.end = static_cast<double>(playable) / 48000 + .05;
  track.durationSec += 1;
  o.source = std::move(track);
  bool rejected = false;
  try {
    RenderExport(o, progress, [](std::span<const float>) {});
  } catch (const std::exception&) {
    rejected = true;
  }
  Check(rejected, "explicit trim beyond playable audio remains an error");
}
void SourceEncodingSettings() {
  auto const t = Tone();
  for (int const bits : {8, 32}) {
    auto o = Options(t, bits == 8 ? "export-8.wav" : "export-32.wav", ExportFormat::Wave);
    o.bits = bits;
    ExportProgress progress;
    auto const result = SaveAudioCopy(o, progress);
    Track saved;
    Check(ReadTrackInfo(result.path, saved), "read PCM copy");
    Check(saved.bitDepth == bits && saved.sampleRate == t.sampleRate,
          "PCM bit depth and sample rate retained");
  }
  auto o = Options(t, "export-128.mp3", ExportFormat::Mp3);
  o.mp3Quality = 1;
  o.mp3Bitrate = 128;
  ExportProgress progress;
  auto const result = SaveAudioCopy(o, progress);
  Track saved;
  Check(ReadTrackInfo(result.path, saved), "read source-rate MP3");
  // The library's displayed average includes the Info frame. Check every MPEG frame
  // instead of comparing that rounded average with the encoder's nominal CBR setting.
  auto const bytes = ReadText(result.path);
  size_t offset = 0;
  if (bytes.starts_with("ID3")) {
    offset =
        std::accumulate(bytes.begin() + 6, bytes.begin() + 10, offset, [](size_t sum, char byte) {
          return (sum << 7U) | (static_cast<unsigned char>(byte) & 127U);
        });
    offset += 10;
  }
  int frames = 0;
  while (offset + 4 < bytes.size()) {
    auto const b0 = static_cast<unsigned char>(bytes[offset]);
    auto const b1 = static_cast<unsigned char>(bytes[offset + 1]);
    uint32_t const b2 = static_cast<unsigned char>(bytes[offset + 2]);
    if (b0 != 255 || (b1 & 254u) != 250u) break;
    Check((b2 >> 4U) == 9 && ((b2 >> 2U) & 3U) == 1,
          "every MPEG-1 Layer III frame is 128 kbps at 48 kHz");
    offset += 384 + ((b2 >> 1U) & 1U);
    ++frames;
  }
  Check(frames > 20, "validated audio frames, not just a metadata header");
}
}  // namespace
std::span<const Case> ExportAudioCases() {
  static const Case cases[] = {
      {.name = "eligibility", .run = Eligibility},
      {.name = "background-job-lifecycle", .run = BackgroundExportChecks},
      {.name = "naming-and-titles", .run = NamingAndTitles},
      {.name = "measured-envelope", .run = MeasuredEnvelope},
      {.name = "source-encoding-settings", .run = SourceEncodingSettings},
      {.name = "mp3-playable-duration", .run = Mp3PlayableDuration},
      {.name = "trim-pitch-duration", .run = ExactTrimAndPitch},
      {.name = "outputs-protection-cancellation", .run = OutputsAndProtection}};
  return cases;
}
}  // namespace vw::tests
