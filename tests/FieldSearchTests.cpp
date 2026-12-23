// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "FieldTestSupport.h"
#include "MediaFixtures.h"
#include "core/App.h"
#include "core/TrackRecovery.h"
#include "json/json.hpp"
#include "library/TagReader.h"
#include "ui/AccentRoles.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/CardShuffle.h"
#include "ui/EmptyState.h"
#include "ui/PanelDestination.h"
#include "ui/PlaybackFxButton.h"
#include "ui/QueueRowControls.h"
#include "ui/RowCache.h"
#include "ui/Scroll.h"
#include "ui/SelectableText.h"
#include "ui/SettingsInternal.h"
#include "ui/TextInput.h"
#include "ui/TrackActions.h"
#include "ui/TrackDetails.h"
#include "ui/TrackList.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>

namespace vw::tests::field {
using namespace cr;
using Session = UiSession;

void FractionalTextMotion() {
  Session session;
  class MovingText : public Widget {
   public:
    float offset = 0;
    bool cached = false;
    RowCache cache;
    void paint(Painter& painter) override {
      auto const draw = [](Painter& p) {
        TextStyle style;
        style.size = 18;
        auto const text = p.text().layout(L"Smooth moving text", style, 240);
        p.drawText(text.Get(), {.x = 0, .y = 0}, Rgb(0xFFFFFF));
      };
      painter.save();
      painter.translate(12, 10 + offset);
      if (cached)
        cache.paint(painter, {.w = 240, .h = 50}, true, draw);
      else
        draw(painter);
      painter.restore();
    }
  };
  auto const text = std::make_shared<MovingText>();
  session.window.setRoot(text);
  auto const centroid = [](auto const& pixels) {
    double sum = 0, weight = 0;
    for (size_t y = 0; y < 80; ++y)
      for (size_t x = 0; x < 300; ++x) {
        double const alpha = pixels[(y * 300 + x) * 4 + 3];
        sum += static_cast<double>(y) * alpha;
        weight += alpha;
      }
    Check(weight > 100, "moving text has visible glyphs");
    return sum / weight;
  };
  for (bool const cached : {false, true}) {
    text->cached = cached;
    text->offset = 0;
    Render(session, *text, 300, 80);
    double const start = centroid(Render(session, *text, 300, 80));
    double previous = start;
    for (float const offset : {0.25f, 0.5f, 0.75f}) {
      text->offset = offset;
      double const next = centroid(Render(session, *text, 300, 80));
      Check(next - previous > 0.08 && next - previous < 0.45,
            std::string(cached ? "cached" : "live") +
                " fractional text step: " + std::to_string(next - previous));
      previous = next;
    }
    Near(previous - start, 0.75, 0.18);
  }
}

void SearchFilteringTracksIdentity() {
  Session session;
  std::vector<Track> tracks;
  for (auto const* title : {"2 Alpha", "22 Beta", "23 Gamma"}) {
    Track track;
    track.title = title;
    track.path = std::string("C:\\Synthetic\\") + title + ".wav";
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  auto const page = MakeSearchPage();
  session.window.setRoot(page);
  page->setFilter(L"2");
  page->arrange({.w = 1100, .h = 500});
  auto* list = dynamic_cast<TrackList*>(Named(*page, L"Search results"));
  Check((list != nullptr) && list->indices().size() == 3,
        "search initially contains all three matches");
  auto* items = dynamic_cast<VirtualItems*>(list->children().front().get());
  Check(items != nullptr, "search keeps its virtualized rows");
  Render(session, *list, 1100, 400);
  auto const* retained = items->realized(1);
  float const originalY = retained->bounds().y;
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"22");
  page->arrange({.w = 1100, .h = 500});
  Check(list->indices().size() == 1 && items->realized(0) == retained,
        "filter immediately updates data and retains the matching track widget");
  Animator::I().setFrameTime(NowMs() + 70);
  Render(session, *list, 1100, 400);
  Check(retained->bounds().y > 4 && retained->bounds().y < originalY,
        "surviving track moves through an intermediate position");
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"223");
  page->arrange({.w = 1100, .h = 500});
  Check(list->indices().empty() && items->children().empty(),
        "departing tracks are immediately removed from input and accessibility children");
  Animator::I().setFrameTime(NowMs() + 35);
  auto const departing = Render(session, *list, 1100, 400);
  Check(std::ranges::any_of(departing, [](auto byte) { return byte != 0; }),
        "last matching track remains visible during its exit");
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"22");
  page->arrange({.w = 1100, .h = 500});
  Check(items->realized(0) == retained,
        "rapid reversal revives the departing track without duplicates");
  page->setFilter(L"223");
  page->arrange({.w = 1100, .h = 500});
  double const start = NowMs();
  Animator::I().setFrameTime(start + 100);
  auto const entering = Render(session, *page, 1100, 500);
  Animator::I().setFrameTime(start + 200);
  auto const middle = Render(session, *page, 1100, 500);
  Animator::I().setFrameTime(start + 400);
  auto const empty = Render(session, *page, 1100, 500);
  Check(entering != middle && middle != empty, "empty message and magnifier enter progressively");
  auto const blankList = Render(session, *list, 1100, 400);
  Check(std::ranges::all_of(blankList, [](auto byte) { return byte == 0; }),
        "departed rows are retired after the exit");
  Animator::I().setFrameTime(NowMs());
  page->setFilter(L"2");
  page->arrange({.w = 1100, .h = 500});
  Check(list->indices().size() == 3 && items->children().size() == 3,
        "matches return immediately when the query is corrected");
  Animator::I().setFrameTime(NowMs() + 60);
  auto const returning = Render(session, *page, 1100, 500);
  Animator::I().setFrameTime(NowMs() + 400);
  Check(returning != Render(session, *page, 1100, 500),
        "returning matches and empty-state exit animate");
}

void SearchSortScrollsSmoothly() {
  Session session;
  std::vector<Track> tracks;
  for (int i = 0; i < 100; ++i) {
    Track track;
    track.path = "C:\\Synthetic\\search-" + std::to_string(i) + ".wav";
    track.title = "Song " + std::to_string(i);
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  auto const page = MakeSearchPage();
  session.window.setRoot(page);
  page->setFilter(L"Song");
  page->arrange({.w = 1100, .h = 500});
  auto* list = dynamic_cast<TrackList*>(Named(*page, L"Search results"));
  Check(list != nullptr, "search result list exists");
  list->scrollTo(900, false);
  auto* direction = Named(*page, L"A to Z");
  Check(direction != nullptr, "search sort direction exists");
  direction->invoke();
  Near(list->offset(), 900, 0.01);
  Animator::I().setFrameTime(NowMs() + 25);
  Render(session, *list, 1100, 400);
  Check(list->offset() > 0 && list->offset() < 900, "search sorting animates toward the top");
}
void ArtworkRotationMatchesPixels() {
  Session session;
  session.window.setRoot(std::make_shared<Widget>());
  DecodedImage original;
  original.width = original.height = 4;
  original.bgra.resize(64);
  for (size_t pixel = 0; pixel < 16; ++pixel) {
    original.bgra[pixel * 4] = static_cast<uint8_t>(pixel * 12);
    original.bgra[pixel * 4 + 1] = static_cast<uint8_t>(255 - pixel * 12);
    original.bgra[pixel * 4 + 3] = 255;
  }
  auto const path = TestPath("rotation.png");
  Check(SaveSquarePng(original, 0, 0, 4, path), "rotation fixture saves");
  auto baseline = DecodeImageFile(path.c_str(), 2048);
  Check(baseline.ok(), "rotation fixture decodes");
  for (unsigned const quarterTurns : {1u, 2u, 4u}) {
    DecodedImage result;
    art_detail::ShowImageCropper(
        path.wstring(),
        [&](const DecodedImage& image, float, float, float) {
          result = image;
          session.window.closePopups();
        },
        [&] { session.window.closePopups(); });
    auto* card = session.window.uiaPopups().back();
    Check(card->shareModalBackdrop, "cropper retains the editor backdrop");
    if (quarterTurns == 2)
      Named(*card, L"Rotate 180 degrees")->invoke();
    else
      for (unsigned i = 0; i < quarterTurns; ++i)
        Named(*card, L"Rotate 90 degrees")->invoke();
    Named(*card, L"Use Image")->invoke();
    Check(result.ok(), "rotated pixels reach the save callback");
    size_t sourcePixel = 0;
    if (quarterTurns == 1)
      sourcePixel = static_cast<size_t>(baseline.height - 1) * baseline.width;
    else if (quarterTurns == 2)
      sourcePixel = baseline.bgra.size() / 4 - 1;
    for (size_t channel = 0; channel < 4; ++channel)
      Check(result.bgra[channel] == baseline.bgra[sourcePixel * 4 + channel],
            "saved image orientation matches rotation controls");
  }
}
void RecycleGeneratedFixture() {
  Session const session;
  auto const path = WriteWave("recycle-generated-fixture.wav");
  auto const retained = WriteWave("retained-recycle-neighbour.wav");
  bool const recycled = MoveTrackFileToRecycleBin(path.wstring());
  Check(std::filesystem::exists(path) != recycled,
        "recycling removes the fixture or safely retains it when Windows refuses recycling");
  Check(std::filesystem::exists(retained), "neighbouring file is untouched");
  Check(!MoveTrackFileToRecycleBin(retained.parent_path().wstring()), "directories are rejected");
  Check(std::filesystem::exists(retained), "rejected directory operation preserves contents");
  Check(!MoveTrackFileToRecycleBin((path.parent_path() / L"missing-recycle-fixture.wav").wstring()),
        "missing file reports failure");
}

void LegacyNetworkRecovery() {
  Session const session;
  namespace fs = std::filesystem;
  auto const path = WriteWave("network-recovery-generated.wav");
  std::ifstream before(path, std::ios::binary);
  std::string const expected((std::istreambuf_iterator<char>(before)), {});
  before.close();
  auto const seedLegacyCopy = [](const fs::path& original, const std::string& id) {
    auto const folder = TestPath("track-recovery") / fs::path(id);
    fs::create_directories(folder);
    auto const payload = folder / original.filename();
    fs::copy_file(original, payload);
    std::wstring backup = payload.wstring(), recycledPath;
    bool const recycled = RecycleLocalTrack(backup, &recycledPath);
    if (recycled) backup = recycledPath;
    WriteText(folder / L"record.json", nlohmann::json{{"version", 1},
                                                      {"id", id},
                                                      {"original", PathToUtf8(original)},
                                                      {"backup", PathToUtf8(fs::path(backup))},
                                                      {"recycled", recycled},
                                                      {"restored", false}}
                                           .dump());
    fs::remove(original);  // Generated legacy source fixture only.
  };
  seedLegacyCopy(path, "{11111111-1111-1111-1111-111111111111}");
  auto entries = ListTrackRecovery();
  auto entry = std::ranges::find_if(
      entries, [&](auto const& candidate) { return fs::path(candidate.original) == path; });
  Check(entry != entries.end(), "original path and local recovery location persist");
  Check(fs::exists(entry->backup), "verified copy survives in the Recycle Bin or local fallback");
  if (!entry->recycled)
    Check(fs::path(entry->backup).parent_path().filename() == fs::path(entry->id),
          "unavailable recycling retains the unique local recovery folder");
  auto const id = entry->id;
  auto const backup = entry->backup;
  WriteWave("network-recovery-generated.wav");
  Check(!RestoreDeletedTrack(id).ok, "restore refuses an existing destination");
  Check(fs::exists(path) && fs::exists(backup), "conflict preserves both files");
  fs::remove(path);  // Generated conflict fixture only.
  auto const result = RestoreDeletedTrack(id);
  Check(result.ok && fs::exists(path), "restore returns file to its original path");
  std::ifstream after(path, std::ios::binary);
  std::string const actual((std::istreambuf_iterator<char>(after)), {});
  Check(actual == expected, "restored bytes exactly match the original");
  after.close();
  Check(!RestoreDeletedTrack(id).ok, "completed record cannot be restored twice");
  Check(!RestoreDeletedTrack("../outside").ok, "recovery IDs cannot escape their root");
  Check(!PermanentlyDeleteNetworkTrack(path.wstring()).ok && fs::exists(path),
        "permanent network deletion refuses local files");
  auto const folder = TestPath("offline-recovery-folder");
  auto const hidden = TestPath("offline-recovery-folder-away");
  fs::create_directories(folder);
  auto const offline = folder / L"offline.wav";
  fs::copy_file(path, offline);
  seedLegacyCopy(offline, "{22222222-2222-2222-2222-222222222222}");
  entries = ListTrackRecovery();
  entry = std::ranges::find_if(
      entries, [&](auto const& candidate) { return fs::path(candidate.original) == offline; });
  Check(entry != entries.end(), "offline recovery record persists");
  auto const offlineId = entry->id;
  fs::rename(folder, hidden);
  Check(!RestoreDeletedTrack(offlineId).ok && fs::exists(entry->backup),
        "unavailable destination preserves recovery copy");
  fs::rename(hidden, folder);
  Check(RestoreDeletedTrack(offlineId).ok && fs::exists(offline),
        "restore can be retried after reconnecting");
  Check(IsNetworkTrack(L"\\\\server\\music\\track.mp3"), "UNC tracks select network recovery");
  Check(!IsNetworkTrack(path.wstring()), "local fixture retains ordinary recycle flow");
}

}  // namespace vw::tests::field
