#pragma once

#include "library/TagReader.h"
#include "util/File.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

namespace vw::tags {

namespace fs = std::filesystem;

struct FileReader {
    UniqueFile f;
    uint64_t size = 0;
    explicit FileReader(const fs::path& p) : f(OpenFile(p, L"rb").file) {
        if (!f) return;
        // A file whose length cannot be measured is treated as unreadable (size stays 0, so every read fails).
        if (_fseeki64(f.get(), 0, SEEK_END) != 0) return;
        const __int64 end = _ftelli64(f.get());
        if (end < 0 || _fseeki64(f.get(), 0, SEEK_SET) != 0) return;
        size = static_cast<uint64_t>(end);
    }
    [[nodiscard]] bool ok() const { return f != nullptr; }
    bool read(uint64_t off, void* buf, size_t n) const {
        if (!f || off > size || n > size - off) return false;
        if (_fseeki64(f.get(), static_cast<__int64>(off), SEEK_SET) != 0) return false;
        return n == 0 || fread(buf, 1, n, f.get()) == n;
    }
    [[nodiscard]] std::vector<uint8_t> bytes(uint64_t off, size_t n) const {
        if (off >= size) return {};
        n = static_cast<size_t>(std::min<uint64_t>(n, size - off));
        std::vector<uint8_t> v(n);
        if ((n != 0u) && !read(off, v.data(), n)) v.clear();
        return v;
    }
};

uint32_t be32(const uint8_t* p);
uint32_t be24(const uint8_t* p);
uint32_t be16(const uint8_t* p);
uint32_t le32(const uint8_t* p);
uint32_t le16(const uint8_t* p);
uint32_t synchsafe(const uint8_t* p);
int LeadingInt(const std::string& s);
std::string StripNuls(std::string s);
std::string JoinNonEmpty(const std::vector<std::string>& v, const char* sep);
int BitrateKbps(uint64_t bytes, double seconds);

using Comments = std::vector<std::pair<std::string, std::string>>;
bool ParseVorbisComments(const uint8_t* d, size_t n, Comments& out);
std::vector<std::string> CommentAll(const Comments& c, const char* key);
std::string CommentFirst(const Comments& c, const char* key);
void ApplyComments(const Comments& c, Track& t);

struct Id3Tag {
    bool ok = false;
    int ver = 0;
    uint8_t flags = 0;
    uint64_t end = 0;  // first byte after the tag (including padding)
};

struct Id3FrameInfo {
    std::string id;  // normalised to 4 chars when possible (v2.2 ids are mapped)
    uint64_t dataOff = 0;
    uint32_t size = 0;
    bool unsync = false;
};

Id3Tag ParseId3Header(FileReader const& r, uint64_t at = 0);
std::vector<uint8_t> Deunsync(const std::vector<uint8_t>& in);
std::string MapV22(const std::string& id);
std::vector<std::string> DecodeId3Strings(const uint8_t* d, size_t n, size_t start = 0);
size_t SkipId3String(const uint8_t* d, size_t n, size_t p, uint8_t enc);
std::string ReadId3Lyrics(const FileReader& r);
void ReadMp3(const FileReader& r, Track& t);
bool ReadFlac(const FileReader& r, Track& t, std::string* lyricsOut = nullptr);
bool ReadWav(const FileReader& r, Track& t);
bool ReadMp4(const FileReader& r, Track& t, std::string* lyricsOut = nullptr);
bool ReadOgg(const FileReader& r, Track& t, std::string* lyricsOut = nullptr);

template <class F>
void ForEachId3Frame(const FileReader& r, const Id3Tag& tag, F cb) {
    uint64_t pos = 10;
    if (tag.flags & 0x40u) {  // extended header
        uint8_t e[4];
        if (!r.read(10, e, 4)) return;
        pos = 10 + (tag.ver == 4 ? synchsafe(e) : be32(e) + 4);
    }
    const uint32_t hdr = tag.ver == 2 ? 6 : 10;
    while (pos + hdr <= tag.end) {
        uint8_t h[10];
        if (!r.read(pos, h, hdr)) break;
        if (h[0] == 0) break;  // padding
        Id3FrameInfo f;
        uint32_t flags = 0;
        if (tag.ver == 2) {
            f.id = MapV22(std::string(reinterpret_cast<char*>(h), 3));
            f.size = be24(h + 3);
        } else {
            f.id.assign(reinterpret_cast<char*>(h), 4);
            f.size = tag.ver == 4 ? synchsafe(h + 4) : be32(h + 4);
            flags = be16(h + 8);
        }
        f.dataOff = pos + hdr;
        if (f.dataOff + f.size > tag.end) break;
        pos = f.dataOff + f.size;

        bool skip = false;
        if (tag.ver == 3) {
            if (flags & 0x00C0u) skip = true;  // compressed / encrypted
            if (flags & 0x0020u) {
                f.dataOff += 1;
                if (f.size) f.size -= 1;
            }  // grouping byte
        } else if (tag.ver == 4) {
            if (flags & 0x000Cu) skip = true;  // compressed / encrypted
            if (flags & 0x0040u) {
                f.dataOff += 1;
                if (f.size) f.size -= 1;
            }  // grouping byte
            if (flags & 0x0001u) {
                f.dataOff += 4;
                f.size = f.size > 4 ? f.size - 4 : 0;
            }  // data length indicator
            if (flags & 0x0002u) f.unsync = true;
        }
        if (tag.ver == 3 && (tag.flags & 0x80u)) f.unsync = true;
        if (skip) continue;
        if (!cb(f)) break;
    }
}

}  // namespace vw::tags
