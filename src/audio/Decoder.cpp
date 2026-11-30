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
#include <cstdio>
#include <cstring>
#include <vector>

// stb_vorbis is compiled as C in its own object; only the declarations are needed here.
#define STB_VORBIS_HEADER_ONLY
extern "C" {
#include "stb_vorbis.c"
}

namespace vw {

using Microsoft::WRL::ComPtr;

static std::wstring ExtOf(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    size_t sep = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos || (sep != std::wstring::npos && dot < sep)) return L"";
    std::wstring e = path.substr(dot);
    for (auto& c : e)
        c = (wchar_t)towlower(c);
    return e;
}

// -------------------------------------------------------------------------------------------------
// miniaudio: WAV / FLAC / MP3
// -------------------------------------------------------------------------------------------------
class MaDecoder : public IDecoder {
public:
    ~MaDecoder() override {
        if (m_open) ma_decoder_uninit(&m_dec);
    }

    bool open(const std::wstring& path, uint32_t outRate) override {
        ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 2, outRate);
        if (ma_decoder_init_file_w(path.c_str(), &cfg, &m_dec) != MA_SUCCESS) return false;
        m_open = true;
        std::wstring ext = ExtOf(path);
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
        ma_result r = ma_decoder_read_pcm_frames(&m_dec, dst, frames, &got);
        if (r != MA_SUCCESS && r != MA_AT_END) return (size_t)got;
        return (size_t)got;
    }
    bool seek(uint64_t frame) override { return ma_decoder_seek_to_pcm_frame(&m_dec, frame) == MA_SUCCESS; }
    uint64_t totalFrames() const override { return m_total; }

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
    ~VorbisDecoder() override {
        if (m_v) stb_vorbis_close(m_v);
    }

    bool open(const std::wstring& path, uint32_t outRate) override {
        OpenedFile opened = OpenFile(path, L"rb");
        if (!opened.file) {
            Log("vorbis: cannot open '%s': %s", Narrow(path).c_str(), ErrnoMessage(opened.error).c_str());
            return false;
        }
        int err = 0;
        // The decoder only borrows the FILE (close_on_free = 0); m_file owns it and outlives m_v (see the destructor).
        m_v = stb_vorbis_open_file(opened.file.get(), 0, &err, nullptr);
        if (!m_v) {
            Log("vorbis: '%s' is not a readable Ogg Vorbis file (stb_vorbis error %d)", Narrow(path).c_str(), err);
            return false;
        }
        m_file = std::move(opened.file);
        const stb_vorbis_info info = stb_vorbis_get_info(m_v);
        if (info.sample_rate == 0 || outRate == 0) {
            Log("vorbis: '%s' reports a sample rate of 0", Narrow(path).c_str());
            return false;
        }
        m_srcRate = info.sample_rate;
        m_outRate = outRate;
        unsigned int len = stb_vorbis_stream_length_in_samples(m_v);
        m_total = (uint64_t)((double)len * outRate / m_srcRate);
        m_ratio = (double)m_srcRate / outRate;
        return true;
    }

    size_t read(float* dst, size_t frames) override {
        if (m_srcRate == m_outRate) {
            int n = stb_vorbis_get_samples_float_interleaved(m_v, 2, dst, (int)frames * 2);
            return (size_t)std::max(0, n);
        }
        size_t produced = 0;
        while (produced < frames) {
            // Make sure we hold two source frames around the current read position.
            while (m_bufFrames < 2 || m_phase + 1 >= (double)m_bufFrames + (double)m_bufStart) {
                if (!refill()) return produced;
            }
            double local = m_phase - (double)m_bufStart;
            size_t i0 = (size_t)local;
            float frac = (float)(local - (double)i0);
            for (int c = 0; c < 2; ++c) {
                float a = m_buf[i0 * 2 + (size_t)c], b = m_buf[(i0 + 1) * 2 + (size_t)c];
                dst[produced * 2 + (size_t)c] = a + (b - a) * frac;
            }
            ++produced;
            m_phase += m_ratio;
        }
        return produced;
    }

    bool seek(uint64_t frame) override {
        unsigned int srcFrame = (unsigned int)((double)frame * m_ratio);
        m_buf.clear();
        m_bufFrames = 0;
        m_bufStart = srcFrame;
        m_phase = (double)srcFrame;
        return stb_vorbis_seek(m_v, srcFrame) != 0;
    }
    uint64_t totalFrames() const override { return m_total; }

private:
    bool refill() {
        // Keep the last frame so interpolation is continuous across chunks.
        std::vector<float> next;
        if (m_bufFrames > 0) {
            size_t drop = (size_t)std::max(0.0, std::floor(m_phase - (double)m_bufStart));
            if (drop >= m_bufFrames) drop = m_bufFrames - 1;
            next.assign(m_buf.begin() + (long)(drop * 2), m_buf.end());
            m_bufStart += drop;
        }
        std::vector<float> chunk(4096 * 2);
        int n = stb_vorbis_get_samples_float_interleaved(m_v, 2, chunk.data(), 4096 * 2);
        if (n <= 0) return false;
        next.insert(next.end(), chunk.begin(), chunk.begin() + (long)n * 2);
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
    ~MfDecoder() override { m_reader.Reset(); }

    bool open(const std::wstring& path, uint32_t outRate) override {
        static bool started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        if (!started) return false;
        m_rate = outRate;
        ComPtr<IMFAttributes> attrs;
        MFCreateAttributes(&attrs, 1);
        if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.Get(), &m_reader))) return false;
        m_reader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
        m_reader->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);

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
            m_total = (uint64_t)((double)pv.uhVal.QuadPart / 1e7 * outRate);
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
            size_t avail = (m_left.size() - m_pos) / 2;
            size_t n = std::min(avail, frames - produced);
            std::memcpy(dst + produced * 2, m_left.data() + m_pos, n * 2 * sizeof(float));
            m_pos += n * 2;
            produced += n;
        }
        return produced;
    }

    bool seek(uint64_t frame) override {
        PROPVARIANT pv;
        InitPropVariantFromInt64((LONGLONG)((double)frame / m_rate * 1e7), &pv);
        HRESULT hr = m_reader->SetCurrentPosition(GUID_NULL, pv);
        PropVariantClear(&pv);
        m_left.clear();
        m_pos = 0;
        m_eof = false;
        return SUCCEEDED(hr);
    }
    uint64_t totalFrames() const override { return m_total; }

private:
    bool fill() {
        if (m_eof) return false;
        for (int attempts = 0; attempts < 64; ++attempts) {
            DWORD flags = 0;
            ComPtr<IMFSample> sample;
            HRESULT hr =
                m_reader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &sample);
            if (FAILED(hr)) {
                m_eof = true;
                return false;
            }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
                m_eof = true;
                if (!sample) return false;
            }
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) continue;
            if (!sample) continue;
            ComPtr<IMFMediaBuffer> buf;
            if (FAILED(sample->ConvertToContiguousBuffer(&buf))) continue;
            BYTE* data = nullptr;
            DWORD len = 0;
            if (FAILED(buf->Lock(&data, nullptr, &len))) continue;
            m_left.assign((float*)data, (float*)data + len / sizeof(float));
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
std::unique_ptr<IDecoder> CreateDecoderFor(const std::wstring& path) {
    std::wstring ext = ExtOf(path);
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
