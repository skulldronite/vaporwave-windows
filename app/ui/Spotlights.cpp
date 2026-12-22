// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Spotlights.h"

#include "core/App.h"
#include "ui/Cards.h"
#include "ui/Icons.h"
#include "ui/Panels.h"
#include "util/Text.h"
#include "util/I18n.h"
#include "util/Counts.h"

#include <algorithm>
#include <cmath>

namespace cr {
const wchar_t* SpotlightTitle(SpotlightKind kind) {
  static const wchar_t* titles[] = {TrNoop(L"Recently Added"), TrNoop(L"Most Played"),
                                        TrNoop(L"Recently Played")};
  return TrP(titles[static_cast<size_t>(kind)]);
}
const wchar_t* SpotlightGlyph(SpotlightKind kind) {
  static const wchar_t* glyphs[] = {icon::Recent, icon::Trending, icon::Music};
  return glyphs[static_cast<size_t>(kind)];
}
std::vector<int> SpotlightTracks(SpotlightKind kind) {
  auto const snapshot = Ctl().snap;
  if (!snapshot) return {};
  switch (kind) {
    case SpotlightKind::RecentlyAdded:
      return vw::RecentlyAddedTracks(*snapshot, snapshot->tracks.size());
    case SpotlightKind::MostPlayed:
      return vw::MostPlayedTracks(*snapshot, Ctl().user, snapshot->tracks.size());
    case SpotlightKind::RecentlyPlayed:
      return vw::RecentlyPlayedTracks(*snapshot, Ctl().user, snapshot->tracks.size());
  }
  return {};
}
namespace {
class SpotlightArtwork : public ClickPanel {
 public:
  SpotlightArtwork(SpotlightKind kind, bool hero) : m_kind(kind), m_hero(hero) {
    width = height = hero ? 148.0f : 72.0f;
    focusable = hero && kind == SpotlightKind::MostPlayed;
    a11y.role = focusable ? Role::Button : Role::Image;
    a11y.name = focusable ? Tr(L"Play most played") : SpotlightTitle(kind);
    m_image = std::make_shared<ImageView>(hero ? 16.0f : 12.0f);
    m_placeholder = IconGlyph(SpotlightGlyph(kind), hero ? 52.0f : 26.0f);
    m_placeholder->style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    add(m_image);
    add(m_placeholder);
  }
  void update(const std::vector<int>& tracks) {
    m_request.reset();
    m_image->setBitmap(nullptr);
    m_placeholder->visible = true;
    bool const active = m_hero && m_kind == SpotlightKind::MostPlayed && !tracks.empty();
    if (!active && H()->focus() == this) H()->setFocus(nullptr);
    focusable = active;
    a11y.role = active ? Role::Button : Role::Image;
    a11y.name = active ? Tr(L"Play most played") : SpotlightTitle(m_kind);
    onClick = active ? std::function<void()>{[kind = m_kind] {
      auto const current = SpotlightTracks(kind);
      if (!current.empty()) Ctl().playIndices(current, 0);
    }}
                     : std::function<void()>{};
    if (!Ctl().snap || tracks.empty()) return;
    ItemData data;
    FillCover(data, Ctl().snap->tracks[static_cast<size_t>(tracks.front())], m_hero ? 320 : 128);
    if (data.imageKey.empty()) return;
    if (auto const bitmap = H()->images().peek(data.imageKey)) {
      m_image->setBitmap(bitmap);
      m_placeholder->visible = false;
    } else {
      m_request = std::make_shared<const std::string>(data.imageKey);
      std::weak_ptr<const std::string> const request = m_request;
      std::weak_ptr<ImageView> const image = m_image;
      std::weak_ptr<Label> const placeholder = m_placeholder;
      H()->images().request(data.imageKey, data.imageLoader, [request, image, placeholder] {
        auto const key = request.lock();
        auto const view = image.lock();
        auto const glyph = placeholder.lock();
        if (!key || !view || !glyph) return;
        auto const bitmap = H()->images().peek(*key);
        view->setBitmap(bitmap);
        glyph->visible = bitmap == nullptr;
        Widget::invalidate();
      });
    }
  }
  void arrange(Rect rect) override {
    m_bounds = rect;
    m_image->arrange(localBounds());
    float const size = m_hero ? 64.0f : 40.0f;
    float const glyphHeight = m_placeholder->desired(Size{.w = size, .h = rect.h}).h;
    m_placeholder->arrange(Rect{
        .x = (rect.w - size) / 2, .y = (rect.h - glyphHeight) / 2, .w = size, .h = glyphHeight});
  }
  bool pointer(const PointerEvent& event) override { return onClick && ClickPanel::pointer(event); }
  bool key(const KeyEvent& event) override { return onClick && ClickPanel::key(event); }
  bool invokable() const override { return static_cast<bool>(onClick); }
  void hover(bool on) override {
    m_overlay.animateTo(on && onClick ? 1.0f : 0.0f, 180);
    ClickPanel::hover(on && (!m_hero || static_cast<bool>(onClick)));
  }
  void paint(Painter& painter) override {
    painter.save();
    painter.pushClip(localBounds());
    paintChildren(painter);
    painter.popClip();
    painter.restore();
    float const hover = m_overlay.value();
    if (onClick && hover > 0) {
      painter.fillRound(localBounds(), 16, Color{.r = 0, .g = 0, .b = 0, .a = 0.22f * hover});
      Point const center{.x = m_bounds.w / 2, .y = m_bounds.h / 2};
      painter.fillEllipse(center, 24, 24, Color{.r = 0, .g = 0, .b = 0, .a = 0.55f * hover});
      painter.fillPolygon(
          {Point{.x = center.x - 5, .y = center.y - 9}, Point{.x = center.x + 10, .y = center.y},
           Point{.x = center.x - 5, .y = center.y + 9}},
          Color{.r = 1, .g = 1, .b = 1, .a = hover});
    }
    if (focusable && H()->focus() == this && H()->focusVisible())
      painter.strokeRound(localBounds(), 16, 2, Pal().primary);
  }

 private:
  SpotlightKind m_kind;
  bool m_hero;
  AnimatedFloat m_overlay{0};
  std::shared_ptr<ImageView> m_image;
  std::shared_ptr<Label> m_placeholder;
  std::shared_ptr<const std::string> m_request;
};
class SpotlightTile : public ClickPanel {
 public:
  explicit SpotlightTile(SpotlightKind kind) : m_kind(kind) {
    height = 96;
    padding = Insets(12);
    spacing = 14;
    cross = Align::Center;
    m_art = std::make_shared<SpotlightArtwork>(kind, false);
    add(m_art);
    auto const text = std::make_shared<Stack>(true);
    text->flex = 1;
    text->cross = Align::Stretch;
    text->spacing = 2;
    TextStyle title;
    title.size = 15.5f;
    title.weight = 650;
    title.trim = false;  // a long translation wraps onto a second line instead of being cut
    title.maxLines = 2;
    text->add(std::make_shared<Label>(SpotlightTitle(kind), title));
    m_count = DimLabel(L"", 12.5f, 400);
    text->add(m_count);
    add(text);
    onClick = [kind] {
      OpenDetail(Detail{.kind = Detail::Spotlight, .key = "", .id = static_cast<uint64_t>(kind)});
    };
    refresh();
  }
  void paint(Painter& painter) override {
    ClickPanel::paint(painter);
    if (H()->focus() == this && H()->focusVisible())
      painter.strokeRound(localBounds(), radius, 2, Pal().primary);
  }
  void refresh() {
    auto const tracks = SpotlightTracks(m_kind);
    std::wstring const count = tracks.empty() ? Tr(L"Nothing Yet")
                                              : SongCountW(tracks.size());
    m_count->setText(count);
    a11y.name = std::wstring(SpotlightTitle(m_kind)) + L", " + count;
    m_art->update(tracks);
  }

 private:
  SpotlightKind m_kind;
  std::shared_ptr<SpotlightArtwork> m_art;
  std::shared_ptr<Label> m_count;
};
class SpotlightTiles : public Widget {
 public:
  SpotlightTiles() {
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Spotlight");
    for (auto const kind :
         {SpotlightKind::RecentlyAdded, SpotlightKind::MostPlayed, SpotlightKind::RecentlyPlayed})
      add(std::make_shared<SpotlightTile>(kind));
  }
  void refresh() const {
    for (auto const& child : m_kids)
      dynamic_cast<SpotlightTile&>(*child).refresh();
  }
  Size measure(Size avail) override {
    int const columns = columnCount(avail.w);
    int const rows = (3 + columns - 1) / columns;
    return Size{.w = avail.w, .h = static_cast<float>(rows) * 108 - 12};
  }
  void arrange(Rect rect) override {
    m_bounds = rect;
    int const columns = columnCount(rect.w);
    float const cell =
        (rect.w - static_cast<float>(columns - 1) * 12) / static_cast<float>(columns);
    for (int i = 0; i < 3; ++i) {
      int const column = i % columns;
      int const row = i / columns;
      m_kids[static_cast<size_t>(i)]->arrange(Rect{.x = static_cast<float>(column) * (cell + 12),
                                                   .y = static_cast<float>(row) * 108,
                                                   .w = cell,
                                                   .h = 96});
    }
  }

 private:
  static int columnCount(float width) {
    return std::clamp(static_cast<int>((width + 12) / 242), 1, 3);
  }
};
}  // namespace
std::shared_ptr<Widget> MakeSpotlightTiles() {
  return std::make_shared<SpotlightTiles>();
}
void RefreshSpotlightTiles(const Widget& tiles) {
  dynamic_cast<const SpotlightTiles&>(tiles).refresh();
}
std::shared_ptr<Widget> MakeSpotlightArtwork(SpotlightKind kind) {
  return std::make_shared<SpotlightArtwork>(kind, true);
}
void UpdateSpotlightArtwork(Widget& artwork, const std::vector<int>& tracks) {
  dynamic_cast<SpotlightArtwork&>(artwork).update(tracks);
}
}  // namespace cr
