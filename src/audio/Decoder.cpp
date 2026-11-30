#include "audio/Decoder.h"

#include "miniaudio.h"
#include "util/File.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

// stb_vorbis is compiled as C in its own object; only the declarations are needed here.
#define STB_VORBIS_HEADER_ONLY
extern "C" {
#include "stb_vorbis.h"
}

namespace vw {

using Microsoft::WRL::ComPtr;

namespace {

std::wstring ExtOf(const std::wstring& path) {
    size_t const dot = path.find_last_of(L'.');
    size_t const sep = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos || (sep != std::wstring::npos && dot < sep)) return L"";
    std::wstring e = path.substr(dot);
    for (auto& c : e)
        c = static_cast<wchar_t>(towlower(c));
    return e;
}

// -------------------------------------------------------------------------------------------------
// miniaudio: WAV / FLAC / MP3
// -------------------------------------------------------------------------------------------------
class MaDecoder : public IDecoder {
public:
    MaDecoder() = default;
    MaDecoder(const MaDecoder&) = delete;
    MaDecoder& operator=(const MaDecoder&) = delete;
    MaDecoder(MaDecoder&&) = delete;
    MaDecoder& operator=(MaDecoder&&) = delete;
    ~MaDecoder() override {
        if (m_open) ma_decoder_uninit(&m_dec);
    }

    bool open(const std::wstring& path, uint32_t outRate) override {
        ma_decoder_config const cfg = ma_decoder_config_init(ma_format_f32, 2, outRate);
        if (ma_decoder_init_file_w(path.c_str(), &cfg, &m_dec) != MA_SUCCESS) return false;
        m_open = true;
        std::wstring const ext = ExtOf(path);
        // Counting MP3 frames means scanning the whole file; the tag reader already knows the exact
        // duration, so the engine is given that as a hint instead.
        if (ext != L".mp3") {
            ma_uint64 n = 0;
            if (ma_decoder_get_length_in_pcm_frames(&m_dec, &n) == MA_SUCCESS) m_total = n;
        }
        return true;
    }
    size_t read(float* dst, size_t frames) override {
        ma_uint64 got = 0;
        ma_result const r = ma_decoder_read_pcm_frames(&m_dec, dst, frames, &got);
        if (r != MA_SUCCESS && r != MA_AT_END) return static_cast<size_t>(got);
        return static_cast<size_t>(got);
    }
    bool seek(uint64_t frame) override { return ma_decoder_seek_to_pcm_frame(&m_dec, frame) == MA_SUCCESS; }
    [[nodiscard]] uint64_t totalFrames() const override { return m_total; }

private:
    ma_decoder m_dec{};
    bool m_open = false;
    uint64_t m_total = 0;
};

// -------------------------------------------------------------------------------------------------
// Ogg Vorbis (stb_vorbis, public domain) with linear-interpolated rate conversion when needed
// -------------------------------------------------------------------------------------------------
class VorbisDecoder : public IDecoder {
public:
    VorbisDecoder() = default;
    VorbisDecoder(const VorbisDecoder&) = delete;
    VorbisDecoder& operator=(const VorbisDecoder&) = delete;
    VorbisDecoder(VorbisDecoder&&) = delete;
    VorbisDecoder& operator=(VorbisDecoder&&) = delete;
    ~VorbisDecoder() override {
        if (m_v != nullptr) stb_vorbis_close(m_v);
    }

    bool open(const std::wstring& path, uint32_t outRate) override {
        OpenedFile opened = OpenFile(path, L"rb");
        if (!opened.file) {
            Log("vorbis: cannot open '{}': {}", Narrow(path).c_str(), ErrnoMessage(opened.error).c_str());
            return false;
        }
        int err = 0;
        // The decoder only borrows the FILE (close_on_free = 0); m_file owns it and outlives m_v (see the destructor).
        m_v = stb_vorbis_open_file(opened.file.get(), 0, &err, nullptr);
        if (m_v == nullptr) {
            Log("vorbis: '{}' is not a readable Ogg Vorbis file (stb_vorbis error {})", Narrow(path).c_str(), err);
            return false;
        }
        m_file = std::move(opened.file);
        const stb_vorbis_info info = stb_vorbis_get_info(m_v);
        if (info.sample_rate == 0 || outRate == 0) {
            Log("vorbis: '{}' reports a sample rate of 0", Narrow(path).c_str());
            return false;
        }
        m_srcRate = info.sample_rate;
        m_outRate = outRate;
        unsigned int const len = stb_vorbis_stream_length_in_samples(m_v);
        m_total = static_cast<uint64_t>(static_cast<double>(len) * outRate / m_srcRate);
        m_ratio = static_cast<double>(m_srcRate) / outRate;
        return true;
    }

    size_t read(float* dst, size_t frames) override {
        if (m_srcRate == m_outRate) {
            const size_t requested = std::min(frames, static_cast<size_t>(std::numeric_limits<int>::max() / 2));
            const int n = stb_vorbis_get_samples_float_interleaved(m_v, 2, dst, static_cast<int>(requested * 2));
            return static_cast<size_t>(std::max(0, n));
        }
        size_t produced = 0;
        while (produced < frames) {
            // Make sure we hold two source frames around the current read position.
            while (m_bufFrames < 2 ||
                   m_phase + 1 >= static_cast<double>(m_bufFrames) + static_cast<double>(m_bufStart)) {
                if (!refill()) return produced;
            }
            double const local = m_phase - static_cast<double>(m_bufStart);
            auto const i0 = static_cast<size_t>(local);
            auto const frac = static_cast<float>(local - static_cast<double>(i0));
            for (int c = 0; c < 2; ++c) {
                const float a = m_buf[i0 * 2 + static_cast<size_t>(c)],
                            b = m_buf[(i0 + 1) * 2 + static_cast<size_t>(c)];
                dst[produced * 2 + static_cast<size_t>(c)] = a + (b - a) * frac;
            }
            ++produced;
            m_phase += m_ratio;
        }
        return produced;
    }

    bool seek(uint64_t frame) override {
        const double sourceFrame = static_cast<double>(frame) * m_ratio;
        if (!std::isfinite(sourceFrame) || sourceFrame < 0 ||
            sourceFrame >= static_cast<double>(std::numeric_limits<unsigned int>::max()) + 1.0)
            return false;
        const auto srcFrame = static_cast<unsigned int>(sourceFrame);
        m_buf.clear();
        m_bufFrames = 0;
        m_bufStart = srcFrame;
        m_phase = static_cast<double>(srcFrame);
        return stb_vorbis_seek(m_v, srcFrame) != 0;
    }
    [[nodiscard]] uint64_t totalFrames() const override { return m_total; }

private:
    bool refill() {
        // Keep the last frame so interpolation is continuous across chunks.
        std::vector<float> next;
        if (m_bufFrames > 0) {
            size_t drop = static_cast<size_t>(std::max(0.0, std::floor(m_phase - static_cast<double>(m_bufStart))));
            if (drop >= m_bufFrames) drop = m_bufFrames - 1;
            const auto retained = std::span{m_buf}.subspan(drop * 2);
            next.assign(retained.begin(), retained.end());
            m_bufStart += drop;
        }
        std::vector<float> chunk(size_t{4096} * 2);
        int const n = stb_vorbis_get_samples_float_interleaved(m_v, 2, chunk.data(), 4096 * 2);
        if (n <= 0) return false;
        const auto samples = std::span{chunk}.first(static_cast<size_t>(n) * 2);
        next.insert(next.end(), samples.begin(), samples.end());
        m_buf = std::move(next);
        m_bufFrames = m_buf.size() / 2;
        return true;
    }

    UniqueFile m_file;  // declared before m_v: members are destroyed in reverse order, and ~VorbisDecoder closes m_v
    stb_vorbis* m_v = nullptr;
    uint32_t m_srcRate = 44100, m_outRate = 44100;
    double m_ratio = 1.0;
    uint64_t m_total = 0;
    std::vector<float> m_buf;
    size_t m_bufFrames = 0;
    uint64_t m_bufStart = 0;  // source frame index of m_buf[0]
    double m_phase = 0.0;     // source frame position of the next output sample
};

// -------------------------------------------------------------------------------------------------
// Windows Media Foundation: M4A / AAC / ALAC / WMA ...
// -------------------------------------------------------------------------------------------------
class MfDecoder : public IDecoder {
public:
    MfDecoder() = default;
    MfDecoder(const MfDecoder&) = delete;
    MfDecoder& operator=(const MfDecoder&) = delete;
    MfDecoder(MfDecoder&&) = delete;
    MfDecoder& operator=(MfDecoder&&) = delete;
    ~MfDecoder() override { m_reader.Reset(); }

    bool open(const std::wstring& path, uint32_t outRate) override {
        static bool const started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        if (!started) return false;
        m_rate = outRate;
        ComPtr<IMFAttributes> attrs;
        MFCreateAttributes(&attrs, 1);
        if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.Get(), &m_reader))) return false;
        m_reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
        m_reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), TRUE);

        ComPtr<IMFMediaType> type;
        MFCreateMediaType(&type);
        type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
        type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
        type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, outRate);
        type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32);
        type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 8);
        type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, outRate * 8);
        type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
        if (FAILED(m_reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, type.Get())))
            return false;

        PROPVARIANT pv;
        PropVariantInit(&pv);
        if (SUCCEEDED(m_reader->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv)) &&
            pv.vt == VT_UI8)
            m_total = static_cast<uint64_t>(static_cast<double>(pv.uhVal.QuadPart) / 1e7 * outRate);
        PropVariantClear(&pv);
        return true;
    }

    size_t read(float* dst, size_t frames) override {
        size_t produced = 0;
        while (produced < frames) {
            if (m_pos >= m_left.size()) {
                if (!fill()) break;
                continue;
            }
            size_t const avail = (m_left.size() - m_pos) / 2;
            size_t const n = std::min(avail, frames - produced);
            std::memcpy(dst + produced * 2, m_left.data() + m_pos, n * 2 * sizeof(float));
            m_pos += n * 2;
            produced += n;
        }
        return produced;
    }

    bool seek(uint64_t frame) override {
        PROPVARIANT pv;
        const double position = static_cast<double>(frame) / m_rate * 1e7;
        // 2^63 is exactly representable as double; LLONG_MAX rounds up to that excluded boundary.
        if (!std::isfinite(position) || position < 0 || position >= 0x1p63) return false;
        InitPropVariantFromInt64(static_cast<LONGLONG>(position), &pv);
        HRESULT const hr = m_reader->SetCurrentPosition(GUID_NULL, pv);
        PropVariantClear(&pv);
        m_left.clear();
        m_pos = 0;
        m_eof = false;
        return SUCCEEDED(hr);
    }
    [[nodiscard]] uint64_t totalFrames() const override { return m_total; }

private:
    bool fill() {
        if (m_eof) return false;
        for (int attempts = 0; attempts < 64; ++attempts) {
            DWORD flags = 0;
            ComPtr<IMFSample> sample;
            HRESULT const hr = m_reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, nullptr,
                                                    &flags, nullptr, &sample);
            if (FAILED(hr)) {
                m_eof = true;
                return false;
            }
            if ((flags & DWORD{MF_SOURCE_READERF_ENDOFSTREAM}) != 0) {
                m_eof = true;
                if (sample == nullptr) return false;
            }
            if ((flags & DWORD{MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED}) != 0) continue;
            if (sample == nullptr) continue;
            ComPtr<IMFMediaBuffer> buf;
            if (FAILED(sample->ConvertToContiguousBuffer(&buf))) continue;
            BYTE* data = nullptr;
            DWORD len = 0;
            if (FAILED(buf->Lock(&data, nullptr, &len))) continue;
            // Media buffers are byte arrays; copy complete stereo frames without assuming float alignment.
            if (len % (2 * sizeof(float)) != 0) {
                buf->Unlock();
                m_eof = true;
                return false;
            }
            try {
                m_left.resize(len / sizeof(float));
            } catch (...) {
                buf->Unlock();
                throw;
            }
            std::memcpy(m_left.data(), data, len);
            buf->Unlock();
            m_pos = 0;
            if (!m_left.empty()) return true;
        }
        return false;
    }

    ComPtr<IMFSourceReader> m_reader;
    std::vector<float> m_left;
    size_t m_pos = 0;
    bool m_eof = false;
    uint32_t m_rate = 44100;
    uint64_t m_total = 0;
};

// -------------------------------------------------------------------------------------------------
}  // namespace

std::unique_ptr<IDecoder> CreateDecoderFor(const std::wstring& path) {
    std::wstring const ext = ExtOf(path);
    std::unique_ptr<IDecoder> d;
    if (ext == L".mp3" || ext == L".flac" || ext == L".wav")
        d = std::make_unique<MaDecoder>();
    else if (ext == L".ogg" || ext == L".oga")
        d = std::make_unique<VorbisDecoder>();
    else
        d = std::make_unique<MfDecoder>();
    return d;
}

}  // namespace vw
