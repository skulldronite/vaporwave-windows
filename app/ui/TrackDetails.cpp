// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackDetails.h"

#include "audio/ExportAudio.h"
#include "library/TrackEditor.h"
#include "ui/Clipboard.h"
#include "ui/Controls.h"
#include "ui/ExportAudio.h"
#include "ui/ExportFileButton.h"
#include "ui/Panels.h"
#include "ui/Scroll.h"
#include "ui/SelectableText.h"
#include "ui/TrackActions.h"
#include "ui/TrackEditor.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {
namespace {
class CopyPathButton : public IconButton {
 public:
  explicit CopyPathButton(std::wstring path)
      : IconButton(L"", 14, 28, {}, false), m_path(std::move(path)) {
    a11y.name = tooltip = Tr(L"Copy Path");
    onClick = [this] {
      if (!CopyTextToClipboard(m_path)) {
        H()->showToast(Tr(L"Could not copy path"));
        return;
      }
      m_until = NowMs() + 1600;
      m_tick.animateTo(1, 180);
      a11y.name = tooltip = Tr(L"Path Copied");
      invalidate();
    };
  }

 protected:
  void paintGlyph(Painter& p, Rect r, Color ink) override {
    if (m_until > 0 && NowMs() >= m_until) {
      m_until = 0;
      m_tick.animateTo(0, 180);
      a11y.name = tooltip = Tr(L"Copy Path");
    }
    float const t = m_tick.value();
    TextStyle style;
    style.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                    : L"Segoe MDL2 Assets";
    style.size = 14;
    style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    style.trim = false;
    auto const draw = [&](const wchar_t* glyph, float alpha) {
      auto const layout = p.text().layout(glyph, style, r.w);
      DWRITE_TEXT_METRICS metrics{};
      layout->GetMetrics(&metrics);
      p.drawText(layout.Get(), {.x = 0, .y = (r.h - metrics.height) / 2},
                 WithAlpha(ink, ink.a * alpha));
    };
    draw(L"\xE8C8", 1 - t);
    draw(L"\xE73E", t);
    if (m_tick.moving())
      invalidate();
    else if (m_until > 0)
      H()->requestFrameAfter(100);
  }

 private:
  std::wstring m_path;
  AnimatedFloat m_tick{0};
  double m_until = 0;
};
class TrackDetails : public Widget {
 public:
  explicit TrackDetails(const vw::Track& track) {
    // Both child editors are at least as large as this card, so they cover it
    // while it stays alive underneath with the same backdrop.
    dismissOnBackdrop = true;
    build(track);
  }
  void build(const vw::Track& track) {
    clearChildren();
    a11y.role = Role::Pane;
    a11y.name = vw::Widen(track.title);
    TextStyle title;
    title.size = 20;
    title.weight = 700;
    m_title = std::make_shared<Label>(vw::Widen(track.title), title);
    add(m_title);
    m_content = std::make_shared<Stack>(true);
    m_content->cross = Align::Stretch;
    m_content->spacing = 10;
    m_scroll = std::make_shared<ScrollView>();
    m_scroll->setContent(m_content);
    m_scroll->a11y.role = Role::Pane;
    m_scroll->a11y.name = Tr(L"Track Information");
    add(m_scroll);
    row(Tr(L"Artist"), track.artist);
    row(Tr(L"Album"), track.album);
    row(Tr(L"Genre"), track.genreRaw);
    row(Tr(L"Year"), track.year != 0 ? std::to_string(track.year) : "");
    std::string position;
    if (track.trackNo != 0) position = Fmt("Track {}", track.trackNo);
    if (track.discNo != 0)
      position += std::string(position.empty() ? "" : "  -  ") + Fmt("Disc {}", track.discNo);
    row(Tr(L"Position"), position);
    row(Tr(L"Length"), vw::FormatDuration(track.durationSec));
    row(Tr(L"Format"), vw::TechnicalDetails(track));
    std::string channels;
    if (track.channels == 1)
      channels = Tr("Mono");
    else if (track.channels == 2)
      channels = Tr("Stereo");
    else if (track.channels > 0)
      channels = TrN(track.channels, "{} channel", "{} channels");
    row(Tr(L"Channels"), channels);
    row(Tr(L"Size"), vw::FormatFileSize(track.sizeBytes));
    row(Tr(L"Lyrics"), track.hasLyrics ? Tr("Embedded") : "");
    auto const pathHead = std::make_shared<Stack>(false);
    pathHead->cross = Align::Center;
    pathHead->spacing = 4;
    pathHead->add(DimLabel(Tr(L"Path"), 12.0f, 400));
    auto const copy = std::make_shared<CopyPathButton>(vw::Widen(track.path));
    pathHead->add(copy);
    auto const explorer = std::make_shared<IconButton>(
        L"\xE838", 14.0f, 28.0f, [path = track.path] { ShowTrackInExplorer(path); }, false,
        L"Segoe Fluent Icons");
    explorer->a11y.name = explorer->tooltip = Tr(L"Show in Explorer");
    pathHead->add(explorer);
    m_content->add(pathHead);
    m_content->add(std::make_shared<SelectableText>(vw::Widen(track.path)));
    m_close = std::make_shared<IconButton>(
        L"\xE711", 14.0f, 32.0f, [] { H()->closePopups(); }, false, L"Segoe Fluent Icons");
    m_close->a11y.name = m_close->tooltip = Tr(L"Close track information");
    add(m_close);
    m_edit = std::make_shared<IconButton>(
        L"\xE70F", 16.0f, 32.0f,
        [this, track = track] {
          auto const weak = std::weak_ptr<TrackDetails>(
              std::static_pointer_cast<TrackDetails>(shared_from_this()));
          ShowTrackEditor(track, this, [weak](const vw::Track& updated) {
            if (auto const info = weak.lock()) {
              info->build(updated);
              Widget::invalidateLayout();
            }
          });
        },
        false, L"Segoe Fluent Icons");
    m_edit->a11y.name = m_edit->tooltip = Tr(L"Edit Track");
    if (!vw::EditorSupports(vw::PathFromUtf8(track.path))) {
      m_edit->setEnabled(false);
      m_edit->tooltip = Tr(L"Editing is available for MP3, FLAC, M4A and WAV files.");
    }
    add(m_edit);
    m_export.reset();
    if (vw::CanExportAudio(track)) {
      m_export = std::make_shared<ExportFileButton>(
          false, [this, track = track] { ShowExportAudio(track, this); });
      m_export->a11y.name = m_export->tooltip = Tr(L"Transformer");
      add(m_export);
    }
  }
  Size measure(Size avail) override {
    float const dialogWidth = std::min(520.0f, avail.w - 32);
    Size const content = m_content->desired(Size{.w = dialogWidth - 60, .h = 1e6f});
    return Size{.w = dialogWidth, .h = std::min(86 + std::min(500.0f, content.h), avail.h - 32)};
  }
  void arrange(Rect r) override {
    m_bounds = r;
    m_title->arrange(Rect{.x = 24, .y = 20, .w = r.w - (m_export ? 172.0f : 136.0f), .h = 28});
    m_scroll->arrange(Rect{.x = 24, .y = 62, .w = r.w - 48, .h = std::max(1.0f, r.h - 86)});
    m_close->arrange(Rect{.x = r.w - 48, .y = 16, .w = 32, .h = 32});
    m_edit->arrange(Rect{.x = r.w - 84, .y = 16, .w = 32, .h = 32});
    if (m_export) m_export->arrange({.x = r.w - 120, .y = 16, .w = 32, .h = 32});
  }
  void paint(Painter& p) override {
    p.fillRound(localBounds(), 22, Pal().container);
    p.strokeRound(localBounds(), 22, 1, WithAlpha(Pal().outlineVar, 0.8f));
    paintChildren(p);
  }
  bool pointer(const PointerEvent& e) override {
    return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  }

 private:
  void row(const std::wstring& label, const std::string& value) {
    if (value.empty()) return;
    auto const pair = std::make_shared<Stack>(true);
    pair->cross = Align::Stretch;
    pair->spacing = 1;
    TextStyle caption;
    caption.size = 12;
    pair->add(std::make_shared<Label>(label, caption, true));
    auto const text = std::make_shared<SelectableText>(vw::Widen(value));
    std::weak_ptr<SelectableText> const weak = text;
    text->onFocus = [this, weak] {
      if (auto const target = weak.lock()) {
        float const top = target->toWindow(Point{}).y - m_scroll->toWindow(Point{}).y;
        if (top < 0)
          m_scroll->scrollTo(m_scroll->offset() + top, false);
        else if (top + target->bounds().h > m_scroll->bounds().h)
          m_scroll->scrollTo(m_scroll->offset() + top + target->bounds().h - m_scroll->bounds().h,
                             false);
      }
    };
    pair->add(text);
    m_content->add(pair);
  }
  std::shared_ptr<Label> m_title;
  std::shared_ptr<Stack> m_content;
  std::shared_ptr<IconButton> m_close, m_edit, m_export;
  std::shared_ptr<ScrollView> m_scroll;
};
}  // namespace
void ShowTrackDetails(const vw::Track& track) {
  H()->showPopup(std::make_shared<TrackDetails>(track), Point{.x = -1, .y = -1}, true);
}
}  // namespace cr
