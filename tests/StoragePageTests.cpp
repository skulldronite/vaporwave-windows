// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "gfx/CoverDiskCache.h"
#include "gfx/StorageUsage.h"
#include "ui/AlbumRows.h"
#include "ui/FirstFound.h"
#include "ui/SettingsInternal.h"
#include "ui/Spotlights.h"
#include "ui/TrackList.h"
#include "ui/TrackToolbar.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <format>
#include <fstream>
#include <numeric>
#include <thread>

namespace vw::tests {
namespace {
using namespace cr;
namespace fs = std::filesystem;

class Session {
 public:
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;
  Session() : apartment(COINIT_APARTMENTTHREADED) {
    Check(apartment.ok(), "storage/page apartment");
    SetController(&controller);
    WindowOptions options;
    options.hidden = options.warp = true;
    Check(window.create(GetModuleHandleW(nullptr), options), "isolated page window");
  }
  ~Session() {
    Animator::I().setFrameTime(frameTime);
    if (IsWindow(window.hwnd()) != 0) DestroyWindow(window.hwnd());
    SetController(nullptr);
  }
  double frameTime = FrameTimeMs();
  ComApartment apartment;
  Controller controller;
  Window window;
};

template <class T>
T* Kind(Widget& root) {
  if (auto* value = dynamic_cast<T*>(&root)) return value;
  return cr::FirstFound(root.children(), [&](auto const& child) { return Kind<T>(*child); });
}
Widget* Named(Widget& root, std::wstring_view name) {
  if (root.a11y.name == name) return &root;
  return cr::FirstFound(root.children(), [&](auto const& child) { return Named(*child, name); });
}
int Names(Widget const& root, std::wstring_view name) {
  return std::accumulate(root.children().begin(), root.children().end(),
                         root.a11y.name == name ? 1 : 0,
                         [&](int count, auto const& child) { return count + Names(*child, name); });
}
void Layout(Widget& root, float width = 1100, float height = 520) {
  root.measure(Size{.w = width, .h = height});
  root.arrange(Rect{.w = width, .h = height});
}
void Render(Session& session, Widget& root) {
  Check(session.window.gfx().begin(96), "begin page frame");
  Painter painter(session.window.gfx().dc(), &session.window.text());
  root.paint(painter);
  Check(SUCCEEDED(painter.dc()->Flush()), "page frame draws without Direct2D errors");
  session.window.gfx().end();
}
void Library(Session& session) {
  std::vector<Track> tracks;
  for (int i = 0; i < 521; ++i) {
    Track t;
    t.path = "C:\\Synthetic\\storage-" + std::to_string(i) + ".wav";
    t.title = std::format("Song {:03}", 520 - i);
    t.artist = "Artist";
    t.album = "Album";
    t.genreRaw = "Vaporwave";
    t.discNo = i / 100 + 1;
    t.trackNo = i % 100 + 1;
    t.dateAdded = 1796911154 + i;
    t.durationSec = 60;
    FinalizeTrack(t);
    session.controller.user.stats[t.id] = {.count = i + 1, .last = 1796911154 + i};
    tracks.push_back(std::move(t));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
}
DecodedImage Image() {
  DecodedImage image;
  image.width = image.height = 256;
  image.bgra.resize(static_cast<size_t>(256 * 256 * 4), 127);
  return image;
}

void StoragePolicyAndClear() {
  auto const root = TestPath("storage-policy");
  auto const cache = root / L"cover-cache";
  fs::create_directories(cache);
  WriteText(root / L"state.json", "settings");
  WriteText(root / L"library_cache.json", "library");
  WriteText(root / L"custom.png", "custom");
  WriteText(cache / L"keep.txt", "keep");
  CoverDiskSetLimit(0);
  auto const image = Image();
  for (int i = 0; i < 8; ++i)
    CoverDiskStore(cache, "entry" + std::to_string(i), image);
  DecodedImage loaded;
  Check(CoverDiskLoad(cache, "entry0", loaded) && CoverDiskLoad(cache, "entry7", loaded),
        "unlimited disk caching does not evict older artwork");
  auto const usage = ReadStorageUsage(root);
  Check(usage.complete && usage.bytes[0] > (uint64_t{2} << 20U) && usage.bytes[1] == 7 &&
            usage.bytes[2] == 14,
        "usage separates artwork, library and other data");
  CoverDiskSetLimit(uint64_t{1} << 20U);
  CoverDiskTrim(cache);
  Check(ReadStorageUsage(root).bytes[0] < (uint64_t{1} << 20U),
        "lowering a user limit immediately trims existing cache");
  auto const ticket = CoverDiskGeneration();
  Check(CoverDiskClear(cache), "clear cache succeeds");
  CoverDiskStore(cache, "stale", image, ticket);
  Check(!CoverDiskLoad(cache, "stale", loaded), "pre-clear work cannot restore deleted cache");
  Check(fs::exists(cache / L"keep.txt") && ReadText(root / L"state.json") == "settings" &&
            ReadText(root / L"library_cache.json") == "library" &&
            ReadText(root / L"custom.png") == "custom",
        "clear preserves all non-cache user data");
  CoverDiskSetLimit(0);
  CoverDiskStore(cache, "fresh", image, CoverDiskGeneration());
  Check(CoverDiskLoad(cache, "fresh", loaded), "fresh post-clear artwork can be cached");
}

void MemoryClearFencesInFlight() {
  ImageCache cache;
  cache.init(nullptr, nullptr, 0, 1);
  std::atomic<bool> started{false}, release{false};
  int oldReady = 0, freshReady = 0;
  cache.request(
      "same-key",
      [&] {
        started = true;
        double const start = NowMs();
        while (!release && NowMs() - start < 3000)
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
        return DecodedImage{};
      },
      [&] { ++oldReady; });
  double const start = NowMs();
  while (!started && NowMs() - start < 3000)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  Check(started, "first decode starts before clearing memory");
  cache.clear();
  cache.request("same-key", [] { return DecodedImage{}; }, [&] { ++freshReady; });
  release = true;
  while (freshReady == 0 && NowMs() - start < 3000) {
    cache.pump();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  Check(oldReady == 0 && freshReady == 1,
        "old completion cannot notify or consume fresh same-key waiters after clear");
  cache.shutdown();
}

void CategoryClearPreservesShared() {
  auto const root = TestPath("category-ownership");
  auto const cache = root / L"cover-cache";
  CoverDiskSetLimit(0);
  auto const image = Image();
  DecodedImage loaded;
  for (int i = 1; i <= 4; ++i) {
    auto const key = "category" + std::to_string(i);
    CoverDiskClaim(cache, key, static_cast<CoverUse>(i));
    if (i == 1) ReadStorageUsage(root);  // Measurement can race an as-yet queued decode.
    CoverDiskStore(cache, key, image);
  }
  CoverDiskClaim(cache, "multi", CoverUse::Albums);
  CoverDiskStore(cache, "multi", image);
  // Ownership added on a memory hit is flushed without a second decode/store.
  CoverDiskClaim(cache, "multi", CoverUse::Artists);
  CoverDiskStore(cache, "global", image);
  CoverDiskClaim(cache, "global", CoverUse::Albums);
  auto const before = ReadStorageUsage(root);
  uint64_t const sum = std::accumulate(before.artwork.begin(), before.artwork.end(), uint64_t{0});
  Check(sum == before.bytes[0], "chart counts each physical cached byte exactly once");
  for (int i = 1; i <= 4; ++i)
    Check(before.artwork[static_cast<size_t>(i)] > 0, "each group has measured artwork");
  Check(before.artwork[1] > before.artwork[3] && before.artwork[2] > before.artwork[4],
        "shared group entry is apportioned between its owners without duplicate bytes");
  Check(!CoverDiskClearCategory(cache, CoverUse::Global), "no selective global clear action");
  for (int i = 1; i <= 4; ++i) {
    auto const ticket = CoverDiskGeneration();
    Check(CoverDiskClearCategory(cache, static_cast<CoverUse>(i)), "category clear succeeds");
    Check(!CoverDiskLoad(cache, "category" + std::to_string(i), loaded),
          "selected exclusive category is removed");
    Check(CoverDiskLoad(cache, "global", loaded), "selective clear preserves global artwork");
    CoverDiskStore(cache, "stale", image, ticket);
    Check(!CoverDiskLoad(cache, "stale", loaded), "selective clear fences prior queued writes");
    if (i == 1)
      Check(CoverDiskLoad(cache, "multi", loaded), "another page keeps shared image alive");
    if (i == 2)
      Check(!CoverDiskLoad(cache, "multi", loaded), "last category removes unreferenced image");
    for (int j = i + 1; j <= 4; ++j)
      Check(CoverDiskLoad(cache, "category" + std::to_string(j), loaded),
            "selective clear leaves other categories intact");
  }
  Check(CoverDiskClear(cache) && !CoverDiskLoad(cache, "global", loaded),
        "clear all removes global artwork too");
  Check(ReadStorageUsage(root).bytes[0] == 0, "clear all removes ownership metadata too");
  CoverDiskClaim(cache, "source-a", CoverUse::Global, "same-memory-image");
  CoverDiskStore(cache, "source-a", image);
  CoverDiskClaim(cache, "source-b", CoverUse::Albums, "same-memory-image");
  CoverDiskClaim(cache, "source-c", CoverUse::Artists, "same-memory-image");
  auto const aliased = ReadStorageUsage(root);
  Check(aliased.artwork[0] > 0 && aliased.artwork[1] > 0 && aliased.artwork[2] > 0,
        "memory reuse across source signatures claims the pixels actually on disk");
  Check(!CoverDiskLoad(cache, "source-b", loaded) && !CoverDiskLoad(cache, "source-c", loaded),
        "alias accounting creates no duplicate pixel files");
  Check(CoverDiskClearCategory(cache, CoverUse::Albums), "clear aliased album reference");
  CoverDiskClaim(cache, "source-a", CoverUse::Global, "same-memory-image");
  auto const cleared = ReadStorageUsage(root);
  Check(cleared.artwork[1] == 0 && cleared.artwork[2] > 0,
        "later global requests do not resurrect cleared category ownership");
  Check(CoverDiskLoad(cache, "source-a", loaded), "global alias stays protected");
  CoverDiskClaim(cache, "dropped", CoverUse::Albums, "replacement-memory-image");
  CoverDiskClaim(cache, "winner", CoverUse::Artists, "replacement-memory-image");
  CoverDiskStore(cache, "winner", image);
  CoverDiskClaim(cache, "other-source", CoverUse::Genres, "replacement-memory-image");
  Check(ReadStorageUsage(root).artwork[3] > 0,
        "a replacement decode becomes the canonical file when the first job was dropped");
  Check(CoverDiskClear(cache), "clear aliased fixtures");
}

Panel* Card(Widget& root, std::wstring_view title) {
  auto* label = Named(root, title);
  while ((label != nullptr) && (dynamic_cast<Panel*>(label) == nullptr))
    label = label->parent();
  return dynamic_cast<Panel*>(label);
}
void StorageLayoutAndClearButton() {
  Session session;
  auto const cache = CoverDiskDir();
  CoverDiskStore(cache, "clear-from-ui", Image());
  auto const page = std::make_shared<settings_detail::SettingsPage>();
  session.window.setRoot(page);
  auto* storage = dynamic_cast<Panel*>(Named(*page, L"Artwork Cache"));
  Check(storage != nullptr && Named(*page, L"Cache: Unlimited") != nullptr,
        "Storage tile defaults to unlimited and exposes its controls");
  for (const auto* name : {L"Clear album art cache", L"Clear artists cache", L"Clear genres cache",
                           L"Clear playlists cache"})
    Check(Named(*page, name) == nullptr, "selective artwork clear controls are removed");
  for (float const width : {1400.0f, 800.0f}) {
    Layout(*page, width, 800);
    for (const auto* name : {L"Library", L"Default Player", L"Vaporwave for Windows"}) {
      auto* card = Card(*page, name);
      Check(card != nullptr, "compact settings section exists");
      auto const natural = card->desired(Size{.w = card->bounds().w, .h = 1e6f});
      Near(card->bounds().h, natural.h, 0.1);
    }
    auto const* grid = Kind<FoldGrid>(*page);
    Check(grid != nullptr, "settings fold grid exists");
    Render(session, *page);
    Check(Named(*page, L"Default album art preview") == nullptr, "obsolete artwork tile is absent");
    auto const natural = storage->desired({.w = storage->bounds().w, .h = 1e6f});
    Near(storage->bounds().h, natural.h, 0.1);
    Check(natural.h < 130, "one-row cache card reclaims the actions row");
    auto const* size = Named(*storage, L"Cached artwork size");
    auto const* clear = Named(*storage, L"Clear Cache");
    auto const* limit = Named(*storage, L"Cache: Unlimited");
    Check((size != nullptr) && (clear != nullptr) && (limit != nullptr),
          "cache row has its size and both actions");
    Near(size->toWindow({.y = size->bounds().h / 2}).y,
         clear->toWindow({.y = clear->bounds().h / 2}).y, 0.1);
    Check(size->toWindow({.x = size->bounds().w}).x < limit->toWindow({}).x,
          "cache actions sit to the right of the number");
    auto const* open = Named(*page, L"Open Audio Files");
    Check((open != nullptr) && open->invokable(), "settings exposes audio file opening");
  }
  auto const wait = [&] {
    double const start = NowMs();
    auto* clear = Named(*page, L"Clear Cache");
    while (clear && !clear->a11y.enabled && NowMs() - start < 3000) {
      TickStorageCard(*storage);
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    Check(clear && clear->a11y.enabled, "background storage operation finishes");
    return clear;
  };
  wait()->invoke();
  DecodedImage stillCached;
  Check(CoverDiskLoad(cache, "clear-from-ui", stillCached),
        "opening confirmation keeps artwork intact");
  auto popups = session.window.uiaPopups();
  Check(!popups.empty(), "clear cache opens confirmation");
  auto* confirm = Named(*popups.back(), L"Clear Cache");
  Check((confirm != nullptr) && confirm->invokable(), "confirmation exposes clear action");
  confirm->invoke();
  wait();
  DecodedImage loaded;
  Check(!CoverDiskLoad(cache, "clear-from-ui", loaded), "clear button removes persisted artwork");
}

void SpotlightPagination() {
  Session session;
  Library(session);
  for (auto const kind :
       {SpotlightKind::RecentlyAdded, SpotlightKind::MostPlayed, SpotlightKind::RecentlyPlayed}) {
    auto const page = MakeSpotlightPage(kind, [] {});
    session.window.setRoot(page);
    Layout(*page);
    auto* list = Kind<TrackList>(*page);
    Check((list != nullptr) && list->indices().size() == 200,
          "all spotlight pages initially show 200");
    list->scrollTo(1e6f, false);
    float const offset = list->offset();
    auto* more = Named(*page, L"Load 200 more songs");
    Check((more != nullptr) && more->invokable(), "load more is available at the bottom");
    more->invoke();
    Layout(*page);
    Check(list->indices().size() == 400, "second batch adds 200");
    Near(list->offset(), offset, 0.01);
    more = Named(*page, L"Load 121 more songs");
    Check(more != nullptr, "last partial batch has accurate count");
    more->invoke();
    Layout(*page);
    Check(list->indices().size() == 521 && !more->parent()->visible,
          "final batch reaches all eligible tracks and removes footer");
    auto* bar = Kind<TrackToolbar>(*page);
    Check(bar != nullptr, "spotlight has shared toolbar");
    bar->chooseSort(TrackSort::Title, false);
    Layout(*page);
    auto const sorted = SortedTracks(SpotlightTracks(kind), TrackSort::Title, false);
    Check(list->indices().size() == 521 &&
              std::equal(list->indices().begin(), list->indices().end(), sorted.begin()),
          "sort orders the full eligible set and preserves loaded batches");
    Near(list->offset(), offset, 0.01);
    float const before = list->offset();
    double const start = NowMs();
    Animator::I().setFrameTime(start + 30);
    Render(session, *page);
    Check(list->offset() > 0 && list->offset() < before,
          "sorting scrolls through intermediate offsets");
    for (int frame = 1; frame <= 25; ++frame) {
      Animator::I().setFrameTime(start + 30 + frame * 40);
      Render(session, *page);
    }
    Near(list->offset(), 0, 0.01);
  }
}

void StickyControlsAndAlbumOrder() {
  Session session;
  Library(session);
  auto const& snap = *session.controller.snap;
  auto const playlist = session.controller.user.createPlaylist("Sorting test");
  auto* saved = session.controller.user.findPlaylist(playlist);
  for (auto const& track : snap.tracks)
    saved->tracks.push_back(track.id);
  auto const original = saved->tracks;
  std::array<Detail, 7> const details = {
      Detail{.kind = Detail::Album, .key = snap.tracks[0].albumKey},
      Detail{.kind = Detail::Artist, .key = "Artist"},
      Detail{.kind = Detail::Genre, .key = "Vaporwave"},
      Detail{.kind = Detail::Spotlight, .key = {}, .id = 0},
      Detail{.kind = Detail::Spotlight, .key = {}, .id = 1},
      Detail{.kind = Detail::Spotlight, .key = {}, .id = 2},
      Detail{.kind = Detail::Playlist, .key = {}, .id = playlist}};
  for (auto const& detail : details) {
    auto const page = MakeDetailPage(detail, [] {});
    session.window.setRoot(page);
    Layout(*page, 560, 520);
    auto* list = Kind<TrackList>(*page);
    auto* bar = Kind<TrackToolbar>(*page);
    auto const* back = Named(*page, L"Back");
    Check((list != nullptr) && (bar != nullptr) && (back != nullptr),
          "requested detail includes hero and toolbar");
    Check(Names(*page, L"Play all") == 1 && Names(*page, L"Shuffle") == 1,
          "header has no duplicate playback controls");
    float const heroY = back->toWindow({}).y;
    list->scrollTo(800, false);
    Near(back->toWindow({}).y, heroY - 800, 0.01);
    Near(bar->toWindow({}).y, 0, 0.01);
    auto const* shuffle = Named(*bar, L"Shuffle");
    Point const center = shuffle->toWindow(Point{.x = 22, .y = 22});
    Check(page->hitTest(center) == shuffle, "sticky toolbar receives clicks above virtual rows");
    Check(bar->bounds().w <= 560, "toolbar fits narrow detail width");
    auto const* play = Named(*bar, L"Play all");
    Check((play != nullptr) && play->bounds().w == 36 && play->bounds().h == 36,
          "detail Play all button uses a compact36px target");
    Render(session, *page);
    bar->chooseSort(TrackSort::Title, false);
    Layout(*page, 560, 520);
    auto const expected = SortedTracks(list->indices(), TrackSort::Title, false);
    Check(list->indices() == expected, "all detail pages apply chosen ordering");
    if (detail.kind == Detail::Playlist)
      Check(saved->tracks == original, "view sorting never rewrites the playlist");
    if (detail.kind == Detail::Album) {
      auto const natural = BuildAlbumRows(snap, list->indices());
      auto const sortedRows = BuildAlbumRows(snap, list->indices(), false);
      Check(natural.size() > sortedRows.size() && sortedRows.size() == list->indices().size(),
            "explicit album sorts omit interleaved disc headings");
    }
  }
  TrackToolbar toolbar(L"Playlist Order", true, [] {}, [](bool) {});
  std::vector<int> tracks{0, 1, 0};
  std::vector<size_t> positions{0, 2, 3};
  toolbar.chooseSort(std::nullopt, false);
  toolbar.orderPlaylist(tracks, positions);
  Check(positions == std::vector<size_t>({3, 2, 0}),
        "reverse playlist order reverses exact occurrences across missing source entries");
  toolbar.chooseSort(TrackSort::Title, true);
  toolbar.orderPlaylist(tracks, positions);
  std::vector<size_t> duplicates;
  for (size_t i = 0; i < tracks.size(); ++i)
    if (tracks[i] == 0) duplicates.push_back(positions[i]);
  Check(duplicates == std::vector<size_t>({3, 0}),
        "equal duplicates retain stable source positions");
}

void CardShuffleInvokesOnce() {
  MSG pending{};
  while (PeekMessageW(&pending, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE) != 0) {}
  Session session;
  auto const root = std::make_shared<Stack>(true);
  int clicks = 0;
  auto const cards = std::make_shared<Button>(L"Shuffle", [&] { ++clicks; });
  cards->setCardShuffle(true);
  root->add(cards);
  session.window.setRoot(root);
  cards->invoke();
  cards->invoke();  // Repeated activation during the same animation cannot double-play.
  double const start = NowMs();
  session.window.onTick = [&](double) {
    if (NowMs() - start > 850) DestroyWindow(session.window.hwnd());
  };
  session.window.run();
  Check(clicks == 1, "Card shuffle animation invokes shuffle exactly once");
}
}  // namespace
std::span<const Case> StoragePageCases() {
  static const Case cases[] = {
      {.name = "storage-policy-and-clear", .run = StoragePolicyAndClear},
      {.name = "memory-clear-fences-in-flight", .run = MemoryClearFencesInFlight},
      {.name = "category-clear-preserves-shared", .run = CategoryClearPreservesShared},
      {.name = "storage-layout-and-clear-button", .run = StorageLayoutAndClearButton},
      {.name = "spotlight-pagination", .run = SpotlightPagination},
      {.name = "sticky-controls-and-album-order", .run = StickyControlsAndAlbumOrder},
      {.name = "card-shuffle-invokes-once", .run = CardShuffleInvokesOnce}};
  return cases;
}
}  // namespace vw::tests
