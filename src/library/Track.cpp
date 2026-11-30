#include "library/Track.h"

#include "library/Genres.h"
#include "util/Text.h"

#include <cstdio>

namespace vw {

// First artist of a credit like "A; B", "A, B" or "A feat. B".
static std::string FirstArtist(const std::string& credit) {
    std::string s = credit;
    size_t cut = std::string::npos;
    auto consider = [&](size_t p) {
        if (p != std::string::npos && p > 0 && p < cut) cut = p;
    };
    consider(s.find(';'));
    consider(s.find(", "));
    std::string low = Lower(s);
    consider(low.find(" feat"));
    consider(low.find(" ft."));
    consider(low.find(" featuring"));
    consider(low.find(" (feat"));
    consider(low.find(" with "));
    if (cut != std::string::npos) s = s.substr(0, cut);
    s = Trim(s);
    return s.empty() ? credit : s;
}

void FinalizeTrack(Track& t) {
    if (t.id == 0) t.id = Fnv1a64(Lower(t.path));
    if (t.title.empty()) t.title = "Unknown Title";
    if (t.artist.empty()) t.artist = "Unknown Artist";
    if (t.album.empty()) t.album = "Unknown Album";
    if (t.genres.empty()) t.genres = ParseGenres(t.genreRaw);
    t.primaryArtist = FirstArtist(t.artist);
    std::string albumOwner = t.albumArtist.empty() ? t.primaryArtist : FirstArtist(t.albumArtist);
    t.albumKey = Lower(t.album) + "\x1f" + Lower(albumOwner);
    t.searchBlob = Lower(t.title) + "\x1f" + Lower(t.artist) + "\x1f" + Lower(t.album) + "\x1f" + Lower(t.format);
}

std::string TechnicalDetails(const Track& t) {
    std::string s = t.format;
    char buf[48];
    if (t.bitDepth > 16) {
        std::snprintf(buf, sizeof buf, " \xC2\xB7 %d-bit", t.bitDepth);
        s += buf;
    }
    if (t.sampleRate > 0) {
        double khz = t.sampleRate / 1000.0;
        if (khz == (int)khz)
            std::snprintf(buf, sizeof buf, " \xC2\xB7 %d kHz", (int)khz);
        else
            std::snprintf(buf, sizeof buf, " \xC2\xB7 %.1f kHz", khz);
        s += buf;
    }
    if (t.bitrateKbps > 0 && t.format != "FLAC" && t.format != "WAV") {
        std::snprintf(buf, sizeof buf, " \xC2\xB7 %d kbps", t.bitrateKbps);
        s += buf;
    } else if (t.format == "FLAC" || t.format == "WAV") {
        s += " \xC2\xB7 Lossless";
    }
    return s;
}

}  // namespace vw
