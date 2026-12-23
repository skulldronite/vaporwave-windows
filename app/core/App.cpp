// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"

#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

namespace {
vw::Controller*& CurrentController() {
  static vw::Controller* controller = nullptr;
  return controller;
}
}  // namespace
vw::Controller& Ctl() {
  return *CurrentController();
}
bool HasCtl() {
  return CurrentController() != nullptr;
}
const wchar_t* SortGlyph(const wchar_t* label) {
  std::wstring const l = label;
  if (l == Tr(L"Title") || l == Tr(L"Name")) return L"\xE8D2";
  if (l == Tr(L"Album Order")) return L"\xE958";
  if (l == Tr(L"Playlist Order")) return L"\xE8FD";
  if (l == Tr(L"Recently Added")) return L"\xE787";
  if (l == Tr(L"Recently Played")) return L"\xE81C";
  if (l == Tr(L"Most Played")) return L"\xE768";
  if (l == Tr(L"Artist")) return L"\xE77B";
  if (l == Tr(L"Album")) return L"\xE958";
  if (l == Tr(L"Length")) return L"\xE916";
  if (l == Tr(L"Year") || l == Tr(L"Date Added")) return L"\xE787";
  return L"\xE8CB";
}
void SetController(vw::Controller* c) {
  CurrentController() = c;
}

std::wstring Wide(const std::string& s) {
  return vw::Widen(s);
}
bool IsCurrent(vw::TrackId id) {
  return Ctl().hasCur && Ctl().cur.id == id;
}

wchar_t JumpLetter(const std::string& s) {
  std::wstring const title = Wide(vw::Trim(s));
  if (title.empty()) return L'#';
  wchar_t const first = title.front();
  if (first >= L'a' && first <= L'z') return static_cast<wchar_t>(first - L'a' + L'A');
  if (first >= L'A' && first <= L'Z') return first;
  // Symbols and digits belong to #, including Unicode punctuation and numerals.
  WORD type = 0;
  GetStringTypeW(CT_CTYPE1, &first, 1, &type);
  return (type & C1_ALPHA) != 0 ? L'\u03A9' : L'#';
}

const wchar_t* TrackSortName(TrackSort s) {
  switch (s) {
    case TrackSort::Title:
      return TrP(L"Title");
    case TrackSort::Artist:
      return TrP(L"Artist");
    case TrackSort::Album:
      return TrP(L"Album");
    case TrackSort::DateAdded:
      return TrP(L"Date Added");
    case TrackSort::Duration:
      return TrP(L"Length");
    case TrackSort::Year:
      return TrP(L"Year");
  }
  return L"";
}

std::vector<int> AllTrackIndices() {
  std::vector<int> v;
  if (!Ctl().snap) return v;
  v.resize(Ctl().snap->tracks.size());
  for (size_t i = 0; i < v.size(); ++i)
    v[i] = static_cast<int>(i);
  return v;
}

std::vector<int> SortedTracks(const std::vector<int>& source, TrackSort sort, bool asc) {
  std::vector<int> v = source;
  if (!Ctl().snap) return v;
  const auto& tr = Ctl().snap->tracks;
  auto tie = [&](const vw::Track& a, const vw::Track& b) {
    int const c = vw::CompareNoCase(a.title, b.title);
    if (c) return c;
    return vw::CompareNoCase(a.path, b.path);
  };
  std::ranges::stable_sort(v, [&](int ia, int ib) {
    const vw::Track& a = tr[static_cast<size_t>(ia)];
    const vw::Track& b = tr[static_cast<size_t>(ib)];
    int c = 0;
    switch (sort) {
      case TrackSort::Title:
        c = tie(a, b);
        break;
      case TrackSort::Artist:
        c = vw::CompareNoCase(a.primaryArtist, b.primaryArtist);
        if (!c) c = vw::CompareNoCase(a.album, b.album);
        if (!c) {
          if (a.discNo != b.discNo)
            c = a.discNo < b.discNo ? -1 : 1;
          else if (a.trackNo != b.trackNo)
            c = a.trackNo < b.trackNo ? -1 : 1;
        }
        if (!c) c = tie(a, b);
        break;
      case TrackSort::Album:
        c = vw::CompareNoCase(a.album, b.album);
        if (!c) {
          if (a.discNo != b.discNo)
            c = a.discNo < b.discNo ? -1 : 1;
          else if (a.trackNo != b.trackNo)
            c = a.trackNo < b.trackNo ? -1 : 1;
        }
        if (!c) c = tie(a, b);
        break;
      case TrackSort::DateAdded:
        if (a.dateAdded != b.dateAdded)
          c = a.dateAdded < b.dateAdded ? -1 : 1;
        else
          c = tie(a, b);
        break;
      case TrackSort::Duration:
        if (a.durationSec != b.durationSec)
          c = a.durationSec < b.durationSec ? -1 : 1;
        else
          c = tie(a, b);
        break;
      case TrackSort::Year:
        if (a.year != b.year)
          c = a.year < b.year ? -1 : 1;
        else
          c = tie(a, b);
        break;
    }
    return asc ? c < 0 : c > 0;
  });
  return v;
}

std::vector<int> OrderedAlbumTracks(const vw::AlbumInfo& a) {
  std::vector<int> v = a.tracks;
  const auto& tr = Ctl().snap->tracks;
  std::ranges::stable_sort(v, [&](int ia, int ib) {
    const vw::Track& x = tr[static_cast<size_t>(ia)];
    const vw::Track& y = tr[static_cast<size_t>(ib)];
    if (x.discNo != y.discNo) return x.discNo < y.discNo;
    if (x.trackNo != y.trackNo) {
      if (x.trackNo == 0) return false;
      if (y.trackNo == 0) return true;
      return x.trackNo < y.trackNo;
    }
    return vw::CompareNoCase(x.title, y.title) < 0;
  });
  return v;
}

}  // namespace cr
