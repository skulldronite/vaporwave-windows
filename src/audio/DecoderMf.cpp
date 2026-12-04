#include "audio/Decoder.h"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace vw {
namespace {
using Microsoft::WRL::ComPtr;

class MfDecoder : public IDecoder {
public:
    MfDecoder() = default;
    MfDecoder(const MfDecoder&) = delete;
    MfDecoder& operator=(const MfDecoder&) = delete;
    MfDecoder(MfDecoder&&) = delete;
    MfDecoder& operator=(MfDecoder&&) = delete;
    ~MfDecoder() override {
        m_reader.Reset();
        if (m_started) MFShutdown();
    }

    bool open(const std::wstring& path, uint32_t outRate) override {
        if (!m_started) m_started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        if (!m_started || outRate == 0) return false;
        m_reader.Reset();
        m_left.clear();
        m_pos = 0;
        m_eof = false;
        m_total = 0;
        m_rate = outRate;
        ComPtr<IMFAttributes> attrs;
        if (FAILED(MFCreateAttributes(&attrs, 1))) return false;
        if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.Get(), &m_reader))) return false;
        if (FAILED(m_reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE)) ||
            FAILED(m_reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), TRUE)))
            return false;

        ComPtr<IMFMediaType> type;
        if (FAILED(MFCreateMediaType(&type)) || FAILED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) ||
            FAILED(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float)) ||
            FAILED(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2)) ||
            FAILED(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, outRate)) ||
            FAILED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32)) ||
            FAILED(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 8)) ||
            FAILED(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, outRate * 8)) ||
            FAILED(type->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE)))
            return false;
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
    bool m_started = false;
    std::vector<float> m_left;
    size_t m_pos = 0;
    bool m_eof = false;
    uint32_t m_rate = 44100;
    uint64_t m_total = 0;
};

}  // namespace

std::unique_ptr<IDecoder> CreateMediaFoundationDecoder() {
    return std::make_unique<MfDecoder>();
}

}  // namespace vw
