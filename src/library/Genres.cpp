#include "library/Genres.h"

#include "util/Text.h"

#include <set>

namespace vw {

const char* const kUnknownGenre = "Unknown";

static bool IsUnknown(const std::string& v) {
    std::string t = Trim(v);
    if (t.empty()) return true;
    std::string l = Lower(t);
    return l == "unknown" || l == "<unknown>";
}

std::vector<std::string> ParseGenres(const std::string& raw) {
    std::string cleaned = raw;
    for (auto& c : cleaned)
        if (c == '\0') c = ';';
    cleaned = Trim(cleaned);
    if (IsUnknown(cleaned)) return {kUnknownGenre};

    std::vector<std::string> parts;
    for (auto& p : Split(cleaned, ';')) {
        std::string t = Trim(p);
        if (!IsUnknown(t)) parts.push_back(t);
    }
    if (parts.empty()) return {kUnknownGenre};
    if (parts.size() == 1) return parts;

    std::string combined;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) combined += "; ";
        combined += parts[i];
    }
    parts.push_back(combined);

    std::vector<std::string> out;
    std::set<std::string> seen;
    for (auto& p : parts)
        if (seen.insert(Lower(p)).second) out.push_back(p);
    return out;
}

static const char* const kId3v1[] = {"Blues",
                                     "Classic Rock",
                                     "Country",
                                     "Dance",
                                     "Disco",
                                     "Funk",
                                     "Grunge",
                                     "Hip-Hop",
                                     "Jazz",
                                     "Metal",
                                     "New Age",
                                     "Oldies",
                                     "Other",
                                     "Pop",
                                     "R&B",
                                     "Rap",
                                     "Reggae",
                                     "Rock",
                                     "Techno",
                                     "Industrial",
                                     "Alternative",
                                     "Ska",
                                     "Death Metal",
                                     "Pranks",
                                     "Soundtrack",
                                     "Euro-Techno",
                                     "Ambient",
                                     "Trip-Hop",
                                     "Vocal",
                                     "Jazz+Funk",
                                     "Fusion",
                                     "Trance",
                                     "Classical",
                                     "Instrumental",
                                     "Acid",
                                     "House",
                                     "Game",
                                     "Sound Clip",
                                     "Gospel",
                                     "Noise",
                                     "Alternative Rock",
                                     "Bass",
                                     "Soul",
                                     "Punk",
                                     "Space",
                                     "Meditative",
                                     "Instrumental Pop",
                                     "Instrumental Rock",
                                     "Ethnic",
                                     "Gothic",
                                     "Darkwave",
                                     "Techno-Industrial",
                                     "Electronic",
                                     "Pop-Folk",
                                     "Eurodance",
                                     "Dream",
                                     "Southern Rock",
                                     "Comedy",
                                     "Cult",
                                     "Gangsta",
                                     "Top 40",
                                     "Christian Rap",
                                     "Pop/Funk",
                                     "Jungle",
                                     "Native American",
                                     "Cabaret",
                                     "New Wave",
                                     "Psychadelic",
                                     "Rave",
                                     "Showtunes",
                                     "Trailer",
                                     "Lo-Fi",
                                     "Tribal",
                                     "Acid Punk",
                                     "Acid Jazz",
                                     "Polka",
                                     "Retro",
                                     "Musical",
                                     "Rock & Roll",
                                     "Hard Rock",
                                     "Folk",
                                     "Folk-Rock",
                                     "National Folk",
                                     "Swing",
                                     "Fast Fusion",
                                     "Bebop",
                                     "Latin",
                                     "Revival",
                                     "Celtic",
                                     "Bluegrass",
                                     "Avantgarde",
                                     "Gothic Rock",
                                     "Progressive Rock",
                                     "Psychedelic Rock",
                                     "Symphonic Rock",
                                     "Slow Rock",
                                     "Big Band",
                                     "Chorus",
                                     "Easy Listening",
                                     "Acoustic",
                                     "Humour",
                                     "Speech",
                                     "Chanson",
                                     "Opera",
                                     "Chamber Music",
                                     "Sonata",
                                     "Symphony",
                                     "Booty Bass",
                                     "Primus",
                                     "Porn Groove",
                                     "Satire",
                                     "Slow Jam",
                                     "Club",
                                     "Tango",
                                     "Samba",
                                     "Folklore",
                                     "Ballad",
                                     "Power Ballad",
                                     "Rhythmic Soul",
                                     "Freestyle",
                                     "Duet",
                                     "Punk Rock",
                                     "Drum Solo",
                                     "A capella",
                                     "Euro-House",
                                     "Dance Hall"};

const char* Id3v1GenreName(int id) {
    if (id < 0 || id >= (int)(sizeof(kId3v1) / sizeof(kId3v1[0]))) return "";
    return kId3v1[id];
}

std::string ResolveId3Genre(const std::string& rawIn) {
    std::string raw = Trim(rawIn);
    if (raw.empty()) return raw;
    // All digits: "17".
    bool digits = true;
    for (char c : raw)
        if (c < '0' || c > '9') {
            digits = false;
            break;
        }
    if (digits && raw.size() <= 3) {
        std::string n = Id3v1GenreName(std::atoi(raw.c_str()));
        return n.empty() ? raw : n;
    }
    // "(17)" or "(17)Rock" or "(17)(18)".
    std::string result;
    size_t i = 0;
    while (i < raw.size() && raw[i] == '(') {
        size_t close = raw.find(')', i);
        if (close == std::string::npos) break;
        std::string inner = raw.substr(i + 1, close - i - 1);
        if (inner == "RX") {
            if (!result.empty()) result += ";";
            result += "Remix";
        } else if (inner == "CR") {
            if (!result.empty()) result += ";";
            result += "Cover";
        } else if (!inner.empty() && inner[0] != '(') {
            std::string n = Id3v1GenreName(std::atoi(inner.c_str()));
            if (!n.empty()) {
                if (!result.empty()) result += ";";
                result += n;
            }
        }
        i = close + 1;
    }
    std::string rest = Trim(raw.substr(i));
    if (!rest.empty()) {
        bool dup = false;
        for (auto& part : Split(result, ';'))
            if (Lower(part) == Lower(rest)) dup = true;
        if (!dup) {
            if (!result.empty()) result += ";";
            result += rest;
        }
    }
    return result.empty() ? raw : result;
}

}  // namespace vw
