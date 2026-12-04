#include "MediaFixtures.h"
#include "TestSupport.h"
#include "audio/Decoder.h"
#include "library/TagReader.h"
#include "util/Apartment.h"

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <array>
#include <cmath>
#include <cstring>

namespace vw::tests {
namespace {
using Microsoft::WRL::ComPtr;

class MediaRuntime {
public:
    MediaRuntime() { Check(SUCCEEDED(MFStartup(MF_VERSION)), "start fixture Media Foundation runtime"); }
    ~MediaRuntime() { MFShutdown(); }
    MediaRuntime(const MediaRuntime&) = delete;
    MediaRuntime& operator=(const MediaRuntime&) = delete;
    MediaRuntime(MediaRuntime&&) = delete;
    MediaRuntime& operator=(MediaRuntime&&) = delete;
};

uint16_t Crc(std::span<const uint8_t> bytes, unsigned bits, uint16_t polynomial) {
    uint32_t value = 0;
    for (uint8_t const byte : bytes) {
        value ^= static_cast<uint32_t>(byte) << (bits - 8);
        for (unsigned bit = 0; bit < 8; ++bit)
            value = (value << 1u) ^ ((value & (1u << (bits - 1))) != 0 ? polynomial : 0u);
        value &= (1u << bits) - 1;
    }
    return static_cast<uint16_t>(value);
}

void LosslessFlacFrame() {
    // RFC 9639: one fixed-size 4096-frame block, independent stereo constant subframes.
    Bytes file{'f', 'L', 'a', 'C', 0x80, 0, 0, 34};
    Bytes info(34, 0);
    info[0] = info[2] = 0x10;
    uint64_t const packed = (uint64_t{48000} << 44u) | (uint64_t{1} << 41u) | (uint64_t{15} << 36u) | uint64_t{4096};
    for (size_t i = 0; i < 8; ++i)
        info[10 + i] = static_cast<uint8_t>(packed >> ((7 - i) * 8));
    file.insert(file.end(), info.begin(), info.end());
    Bytes frame{0xff, 0xf8, 0x70, 0x18, 0, 0x0f, 0xff};
    frame.push_back(static_cast<uint8_t>(Crc(frame, 8, 0x07)));
    frame.insert(frame.end(), {0, 0x20, 0, 0, 0xe0, 0});
    uint16_t const crc = Crc(frame, 16, 0x8005);
    frame.push_back(static_cast<uint8_t>(crc >> 8u));
    frame.push_back(static_cast<uint8_t>(crc));
    file.insert(file.end(), frame.begin(), frame.end());
    auto const path = TestPath("constant-stereo.flac");
    WriteBytes(path, file);
    auto const decoder = CreateDecoderFor(path.wstring());
    Check(decoder->open(path.wstring(), 48000), "open real lossless FLAC frame");
    Check(decoder->totalFrames() == 4096, "FLAC decoded frame count");
    std::array<float, 8192> pcm{};
    Check(decoder->read(pcm.data(), 4096) == 4096, "decode complete FLAC frame");
    for (size_t i = 0; i < 4096; ++i) {
        Near(pcm[i * 2], 0.25, 0.000001);
        Near(pcm[i * 2 + 1], -0.25, 0.000001);
    }
    Check(decoder->seek(2048) && decoder->read(pcm.data(), 4096) == 2048, "FLAC seek and final short read");
}

void SetAudioType(IMFMediaType* type, GUID subtype, uint32_t bits, uint32_t bytesPerSecond) {
    Check(SUCCEEDED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) &&
              SUCCEEDED(type->SetGUID(MF_MT_SUBTYPE, subtype)) &&
              SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2)) &&
              SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000)) &&
              SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, bits)) &&
              SUCCEEDED(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond)),
          "fixture audio media type");
}

void EncodeAac(const std::filesystem::path& path) {
    ComPtr<IMFSinkWriter> writer;
    Check(SUCCEEDED(MFCreateSinkWriterFromURL(path.c_str(), nullptr, nullptr, &writer)), "create MP4 sink writer");
    ComPtr<IMFMediaType> output, input;
    Check(SUCCEEDED(MFCreateMediaType(&output)) && SUCCEEDED(MFCreateMediaType(&input)), "create encoder types");
    SetAudioType(output.Get(), MFAudioFormat_AAC, 16, 16000);
    DWORD stream = 0;
    Check(SUCCEEDED(writer->AddStream(output.Get(), &stream)), "add AAC output stream");
    SetAudioType(input.Get(), MFAudioFormat_PCM, 16, 192000);
    Check(SUCCEEDED(input->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4)), "set PCM alignment");
    Check(SUCCEEDED(writer->SetInputMediaType(stream, input.Get(), nullptr)), "connect installed AAC encoder");
    Check(SUCCEEDED(writer->BeginWriting()), "start AAC encoding");
    Bytes const wave = MakeWave();
    auto const length = static_cast<DWORD>(wave.size() - 44);
    ComPtr<IMFMediaBuffer> buffer;
    Check(SUCCEEDED(MFCreateMemoryBuffer(length, &buffer)), "create encoder input buffer");
    BYTE* data = nullptr;
    Check(SUCCEEDED(buffer->Lock(&data, nullptr, nullptr)), "lock encoder input");
    std::memcpy(data, wave.data() + 44, length);
    Check(SUCCEEDED(buffer->Unlock()) && SUCCEEDED(buffer->SetCurrentLength(length)), "publish PCM encoder input");
    ComPtr<IMFSample> sample;
    Check(SUCCEEDED(MFCreateSample(&sample)) && SUCCEEDED(sample->AddBuffer(buffer.Get())) &&
              SUCCEEDED(sample->SetSampleTime(0)) && SUCCEEDED(sample->SetSampleDuration(10000000)),
          "timestamp PCM sample");
    Check(SUCCEEDED(writer->WriteSample(stream, sample.Get())) && SUCCEEDED(writer->Finalize()),
          "encode and finalize M4A");
}

void AacMediaFoundationRoundTrip() {
    const ComApartment apartment;
    Check(apartment.ok(), "codec worker COM apartment");
    const MediaRuntime runtime;
    auto const path = TestPath("encoded-stereo.m4a");
    EncodeAac(path);
    Track track;
    Check(ReadTrackInfo(path, track) && track.sampleRate == 48000 && track.channels == 2, "real M4A tags");
    Check(track.durationSec >= 1 && track.durationSec < 1.2, "AAC priming-aware container duration");
    auto const decoder = CreateDecoderFor(path.wstring());
    Check(decoder->open(path.wstring(), 48000), "open Windows encoded AAC through production decoder");
    std::array<float, 2048> pcm{};
    size_t frames = 0;
    double energy = 0;
    for (size_t block = 0; block < 100; ++block) {
        size_t const got = decoder->read(pcm.data(), 1024);
        if (got == 0) break;
        frames += got;
        for (size_t i = 0; i < got * 2; ++i) {
            Check(std::isfinite(pcm[i]) && std::abs(pcm[i]) < 1, "finite bounded AAC output");
            energy += static_cast<double>(pcm[i]) * pcm[i];
        }
    }
    Check(frames >= 48000 && frames < 58000 && energy > 100, "AAC decodes complete audible content");
    Check(decoder->seek(24000) && decoder->read(pcm.data(), 1024) > 0, "Media Foundation seek after EOF");
    Check(decoder->open(path.wstring(), 44100) && decoder->read(pcm.data(), 1024) > 0,
          "Media Foundation reopen resamples and releases its previous reader");
}
}  // namespace

std::span<const Case> CodecCases() {
    static const Case cases[] = {{.name = "flac-lossless-stereo", .run = LosslessFlacFrame},
                                 {.name = "aac-media-foundation-roundtrip", .run = AacMediaFoundationRoundTrip}};
    return cases;
}
}  // namespace vw::tests
