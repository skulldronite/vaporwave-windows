// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/Cards.h"
#include "ui/DetailHeader.h"
#include "ui/EmptyState.h"
#include "ui/Panels.h"
#include "ui/Spotlights.h"
#include "ui/TrackList.h"
#include "ui/TrackSections.h"
#include "ui/TrackToolbar.h"
#include "util/Text.h"

#include <algorithm>
#include <numeric>
#include <utility>

namespace cr {
namespace {
class SpotlightPage : public Page {
 public:
  SpotlightPage(SpotlightKind kind, std::function<void()> back) : m_kind(kind) {
    a11y.name = SpotlightTitle(kind);
    auto const head = MakeDetailHeader();
    auto const backButton = std::make_shared<IconButton>(L"\xE72B", 18.0f, 40.0f, std::move(back),
                                                         false, L"Segoe Fluent Icons");
    backButton->a11y.name = L"Back";
    backButton->tooltip = L"Back";
    head->add(backButton);
    m_artwork = MakeSpotlightArtwork(kind);
    head->add(m_artwork);
    auto const text = std::make_shared<Stack>(true);
    text->flex = 1;
    text->spacing = 4;
    text->centerMain = true;
    TextStyle title;
    title.size = 38;
    title.trim = false;
    title.maxLines = 2;
    title.weight = 750;
    text->add(std::make_shared<Label>(SpotlightTitle(kind), title));
    TextStyle meta;
    meta.size = 14;
    meta.trim = false;
    m_meta = std::make_shared<Label>(L"", meta, true);
    text->add(m_meta);
    head->add(text);
    head->add(MakeDetailActions());  // The hero has no duplicate playback controls.
    m_toolbar = std::make_shared<TrackToolbar>(SpotlightTitle(kind), false, [this] {
      rebuild(true);
      m_list->scrollTo(0, true);
    }, [this](bool shuffle) { play(shuffle); });
    m_footer = std::make_shared<Stack>(true);
    m_footer->padding = Insets(20, 18);
    m_footer->spacing = 10;
    m_footer->cross = Align::Center;
    m_progress = DimLabel(L"", 12.5f, 400);
    m_footer->add(m_progress);
    m_more = std::make_shared<Button>(L"Load 200 more", [this] {
      m_shown = std::min(m_all.size(), m_shown + 200);
      showTracks(true);
    });
    m_footer->add(m_more);
    m_empty = std::make_shared<EmptyState>(SpotlightGlyph(kind), L"Nothing Here Yet",
                                           kind == SpotlightKind::RecentlyAdded
                                               ? L"Add some music to your library first."
                                               : L"Play some songs and they will show up here.");
    m_empty->flex = 0;
    m_empty->height = 220;
    m_list = std::make_shared<TrackList>();
    m_list->setSections(head, m_toolbar, m_empty, m_footer);
    m_list->onPlay = [this](int position) { Ctl().playIndices(m_all, position); };
    m_list->a11y.name = SpotlightTitle(kind);
    add(m_list);
    rebuild(false);
  }
  void shown() override { tick(); }
  void tick() override {
    if (m_seenLibrary != Ctl().libSerial || m_seenUser != Ctl().userSerial) {
      rebuild(true);
    } else if (m_seenTrack != Ctl().trackSerial) {
      m_seenTrack = Ctl().trackSerial;
      m_list->rebind();
    }
  }

 private:
  void play(bool shuffle) const {
    auto const& tracks = m_all;
    if (tracks.empty()) return;
    if (shuffle)
      Ctl().shuffleIndices(tracks);
    else
      Ctl().playIndices(tracks, 0);
  }
  void rebuild(bool keepScroll) {
    m_all = m_toolbar->ordered(SpotlightTracks(m_kind));
    auto const& tracks = m_all;
    double duration = 0;
    if (Ctl().snap)
      duration = std::accumulate(tracks.begin(), tracks.end(), 0.0, [&](double sum, int index) {
        return sum + Ctl().snap->tracks[static_cast<size_t>(index)].durationSec;
      });
    std::string count = std::to_string(tracks.size()) + (tracks.size() == 1 ? " song" : " songs");
    if (duration > 0) count += "  -  " + vw::FormatTotalDuration(duration);
    m_meta->setText(Wide(count));
    UpdateSpotlightArtwork(*m_artwork, tracks);
    showTracks(keepScroll);
    SetPageSectionVisible(*m_empty, tracks.empty());
    m_toolbar->setAvailable(!tracks.empty());
    m_seenLibrary = Ctl().libSerial;
    m_seenUser = Ctl().userSerial;
    m_seenTrack = Ctl().trackSerial;
    invalidateLayout();
  }
  void showTracks(bool keepScroll) {
    size_t const count = std::min(m_shown, m_all.size());
    m_list->setIndices(std::vector<int>(m_all.begin(), m_all.begin() +
                                        static_cast<std::ptrdiff_t>(count)), keepScroll);
    SetPageSectionVisible(*m_footer, count < m_all.size());
    size_t const next = std::min(size_t{200}, m_all.size() - count);
    m_more->setLabel(L"Load " + std::to_wstring(next) + L" more");
    m_more->a11y.name = m_more->tooltip = m_moreLabel(next);
    m_progress->setText(L"Showing " + std::to_wstring(count) + L" of " +
                         std::to_wstring(m_all.size()) + L" songs");
    invalidateLayout();
  }
  static std::wstring m_moreLabel(size_t next) {
    return L"Load " + std::to_wstring(next) + L" more songs";
  }
  SpotlightKind m_kind;
  std::shared_ptr<Widget> m_artwork;
  std::shared_ptr<Label> m_meta;
  std::shared_ptr<TrackToolbar> m_toolbar;
  std::shared_ptr<Stack> m_footer;
  std::shared_ptr<Label> m_progress;
  std::shared_ptr<Button> m_more;
  std::vector<int> m_all;
  size_t m_shown = 200;
  std::shared_ptr<TrackList> m_list;
  std::shared_ptr<EmptyState> m_empty;
  uint64_t m_seenLibrary = 0, m_seenUser = 0, m_seenTrack = 0;
};
}  // namespace
std::shared_ptr<Page> MakeSpotlightPage(SpotlightKind kind, std::function<void()> back) {
  return std::make_shared<SpotlightPage>(kind, std::move(back));
}
}  // namespace cr
