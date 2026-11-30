#include "library/Genres.h"
#include "library/TagReaderInternal.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>

namespace vw::tags {

bool ReadWav(const FileReader& r, Track& t) {
    uint8_t h[12];
    if (!r.read(0, h, 12) || std::memcmp(h, "RIFF", 4) != 0 || std::memcmp(h + 8, "WAVE", 4) != 0) return false;
    uint64_t pos = 12;
    uint32_t byteRate = 0;
    uint64_t dataSize = 0;
    bool haveFmt = false;
    while (pos + 8 <= r.size) {
        uint8_t ch[8];
        if (!r.read(pos, ch, 8)) break;
        uint64_t sz = le32(ch + 4);
        uint64_t const body = pos + 8;
        if (std::memcmp(ch, "fmt ", 4) == 0 && sz >= 16) {
            uint8_t f[16];
            if (r.read(body, f, 16)) {
                t.channels = static_cast<int>(le16(f + 2));
                const uint32_t sampleRate = le32(f + 4);
                if (sampleRate == 0 || sampleRate > static_cast<uint32_t>(std::numeric_limits<int>::max()) ||
                    t.channels == 0)
                    return false;
                t.sampleRate = static_cast<int>(sampleRate);
                byteRate = le32(f + 8);
                t.bitDepth = static_cast<int>(le16(f + 14));
                haveFmt = true;
            }
        } else if (std::memcmp(ch, "data", 4) == 0) {
            if (sz == 0xFFFFFFFFull || body + sz > r.size) sz = r.size - body;
            dataSize = sz;
        } else if (std::memcmp(ch, "LIST", 4) == 0 && sz >= 4) {
            uint8_t lt[4];
            if (r.read(body, lt, 4) && std::memcmp(lt, "INFO", 4) == 0) {
                std::vector<uint8_t> d = r.bytes(body + 4, static_cast<size_t>(std::min<uint64_t>(sz - 4, 1u << 16u)));
                size_t p = 0;
                while (p + 8 <= d.size()) {
                    uint32_t const l = le32(&d[p + 4]);
                    if (p + 8 + l > d.size()) break;
                    std::string val(reinterpret_cast<const char*>(&d[p + 8]), l);
                    val = Trim(StripNuls(val));
                    if (!IsValidUtf8(val.data(), val.size())) val = Latin1ToUtf8(val.data(), val.size());
                    if (std::memcmp(&d[p], "INAM", 4) == 0)
                        t.title = val;
                    else if (std::memcmp(&d[p], "IART", 4) == 0)
                        t.artist = val;
                    else if (std::memcmp(&d[p], "IPRD", 4) == 0)
                        t.album = val;
                    else if (std::memcmp(&d[p], "IGNR", 4) == 0)
                        t.genreRaw = val;
                    else if (std::memcmp(&d[p], "ICRD", 4) == 0)
                        t.year = LeadingInt(val);
                    else if (std::memcmp(&d[p], "ITRK", 4) == 0)
                        t.trackNo = LeadingInt(val);
                    p += 8 + l + (l & 1u);
                }
            }
        }
        pos = body + sz + (sz & 1u);
    }
    if (!haveFmt) return false;
    if (byteRate > 0 && dataSize > 0) {
        t.durationSec = static_cast<double>(dataSize) / byteRate;
        t.bitrateKbps = static_cast<int>(uint64_t{byteRate} * 8 / 1000);
    }
    return true;
}

}  // namespace vw::tags
