#include "library/TagReaderInternal.h"
#include "util/Text.h"

namespace vw {

namespace fs = std::filesystem;
using namespace tags;

namespace {

std::wstring LowerExt(const fs::path& p) {
    std::wstring e = p.extension().wstring();
    for (auto& c : e)
        c = static_cast<wchar_t>(towlower(c));
    return e;
}

}  // namespace

// -------------------------------------------------------------------------------------------------
bool IsScannableExtension(const std::wstring& e) {
    return e == L".mp3" || e == L".flac" || e == L".wav" || e == L".m4a" || e == L".ogg";
}

bool IsPlayableExtension(const std::wstring& e) {
    return IsScannableExtension(e) || e == L".aac" || e == L".mp4" || e == L".wma" || e == L".oga";
}

bool ReadTrackInfo(const fs::path& file, Track& output) {
    const FileReader r(file);
    if (!r.ok()) return false;
    Track t;
    std::wstring const ext = LowerExt(file);
    t.path = PathToUtf8(file);
    t.sizeBytes = r.size;

    bool ok = false;
    if (ext == L".mp3") {
        t.format = "MP3";
        ReadMp3(r, t);
        ok = true;
    } else if (ext == L".flac") {
        t.format = "FLAC";
        ok = ReadFlac(r, t);
    } else if (ext == L".wav") {
        t.format = "WAV";
        ok = ReadWav(r, t);
    } else if (ext == L".m4a" || ext == L".mp4") {
        t.format = "M4A";
        ok = ReadMp4(r, t);
    } else if (ext == L".ogg" || ext == L".oga") {
        t.format = "OGG";
        ok = ReadOgg(r, t);
    } else if (ext == L".aac") {
        t.format = "AAC";
        ok = true;
    } else if (ext == L".wma") {
        t.format = "WMA";
        ok = true;
    } else
        ok = false;
    if (!ok) return false;

    if (t.title.empty()) t.title = PathToUtf8(file.stem());
    if (!t.cover.valid()) t.cover.externalPath = FindFolderCover(file);

    std::error_code ec;
    auto const ft = fs::last_write_time(file, ec);
    if (!ec) t.mtime = static_cast<int64_t>(ft.time_since_epoch().count());
    t.genres.clear();
    FinalizeTrack(t);
    output = std::move(t);
    return true;
}

std::string ReadEmbeddedLyrics(const fs::path& file) {
    const FileReader r(file);
    if (!r.ok()) return {};
    std::wstring const ext = LowerExt(file);
    Track scratch;
    std::string lyrics;
    if (ext == L".mp3") return ReadId3Lyrics(r);
    if (ext == L".flac") {
        ReadFlac(r, scratch, &lyrics);
        return lyrics;
    }
    if (ext == L".m4a" || ext == L".mp4") {
        ReadMp4(r, scratch, &lyrics);
        return lyrics;
    }
    if (ext == L".ogg" || ext == L".oga") {
        ReadOgg(r, scratch, &lyrics);
        return lyrics;
    }
    return {};
}

std::vector<uint8_t> ReadCoverBytes(const Track& t) {
    if (!t.cover.externalPath.empty()) {
        const FileReader r(PathFromUtf8(t.cover.externalPath));
        if (!r.ok() || r.size > 32ull * 1024 * 1024) return {};
        return r.bytes(0, static_cast<size_t>(r.size));
    }
    if (t.cover.size == 0) return {};
    const FileReader r(PathFromUtf8(t.path));
    if (!r.ok() || t.cover.size > 32u * 1024 * 1024 || t.cover.offset > r.size ||
        t.cover.size > r.size - t.cover.offset)
        return {};
    return r.bytes(t.cover.offset, t.cover.size);
}

std::string FindFolderCover(const fs::path& audioFile) {
    static const wchar_t* names[] = {L"cover",    L"folder",        L"front",  L"album",
                                     L"albumart", L"albumartsmall", L"artwork"};
    static const wchar_t* exts[] = {L".jpg", L".jpeg", L".png"};
    std::error_code ec;
    fs::path const dir = audioFile.parent_path();
    for (const auto* n : names)
        for (const auto* e : exts) {
            fs::path const p = dir / (std::wstring(n) + e);
            if (fs::exists(p, ec)) return PathToUtf8(p);
        }
    return {};
}

}  // namespace vw
