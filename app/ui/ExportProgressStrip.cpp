// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ExportProgressStrip.h"

#include "core/App.h"
#include "core/ExportJobs.h"
#include "core/Pickers.h"
#include "ui/Controls.h"
#include "ui/TrackActions.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <format>

namespace cr {
namespace {
class ExportStrip : public Widget {
 public:
  ExportStrip() {
    visible = false;
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Audio Export Progress");
    m_action = std::make_shared<IconButton>(
        L"\xE711", 13.f, 28.f, [] { action(); }, false, L"Segoe Fluent Icons");
    m_action->setNoShrink();
    add(m_action);
    m_close = std::make_shared<IconButton>(
        L"\xE711", 12.f, 28.f,
        [this] {
          m_dismissed = BackgroundExports().revision;
          m_presence.animateTo(0, 160);
        },
        false, L"Segoe Fluent Icons");
    m_close->a11y.name = m_close->tooltip = Tr(L"Dismiss Export Status");
    add(m_close);
  }
  void refresh() {
    auto const& jobs = BackgroundExports();
    if (jobs.revision != m_seen) {
      m_seen = jobs.revision;
      visible = jobs.state != ExportJobs::State::Idle;
      Widget::invalidateLayout();
      invalidate();
    }
    if (visible && jobs.busy()) invalidate();
  }
  Size measure(Size avail) override { return {.w = avail.w, .h = 52}; }
  void arrange(Rect r) override {
    m_bounds = r;
    m_action->arrange({.x = r.w - 64, .y = 8, .w = 28, .h = 28});
    m_close->arrange({.x = r.w - 32, .y = 8, .w = 28, .h = 28});
  }
  void paint(Painter& p) override {
    auto const& jobs = BackgroundExports();
    bool const running = jobs.busy();
    bool const wanted = jobs.state != ExportJobs::State::Idle && jobs.revision != m_dismissed;
    if (m_presence.target() != (wanted ? 1.f : 0.f)) m_presence.animateTo(wanted ? 1.f : 0.f, 180);
    if (!wanted && !m_presence.moving()) {
      visible = false;
      Widget::invalidateLayout();
      return;
    }
    m_close->visible = !running;
    const auto* glyph = jobs.offerFlac ? L"\xE74E" : L"\xE838";
    auto name = jobs.offerFlac ? Tr(L"Save as FLAC") : Tr(L"Show Saved Copy in Explorer");
    float target = jobs.state == ExportJobs::State::Saved ? 1.f : m_fraction.target();
    if (running) {
      glyph = L"\xE711";
      name = Tr(L"Cancel Export");
      target = jobs.progress->fraction.load();
    }
    m_action->setGlyph(glyph);
    m_action->a11y.name = m_action->tooltip = name;
    if (target != m_fraction.target()) m_fraction.animateTo(target, 160);
    p.pushOpacity(m_presence.value(), localBounds());
    p.fillRound(localBounds(), 12, Pal().container);
    p.strokeRound(localBounds(), 12, 1, Pal().outlineVar);
    TextStyle style;
    style.size = 12;
    style.weight = 600;
    std::wstring text =
        running ? std::format(L"{}  {:.0f}%",
                              jobs.progress->checkingPeaks.load() ? Tr(L"Checking MP3 Peaks")
                                                                  : Tr(L"Exporting Audio"),
                              jobs.progress->fraction.load() * 100)
                : jobs.message;
    text += L"  ·  " + vw::Widen(jobs.options.source.title);
    a11y.name = text;
    tooltip = running ? L"" : jobs.message;
    auto const label = p.text().layout(text, style, std::max(1.f, bounds().w - 88), 30);
    p.drawText(label.Get(), {.x = 12, .y = 9}, Pal().text);
    auto track = Rect{.x = 12, .y = 39, .w = std::max(0.f, bounds().w - 24), .h = 3};
    p.fillRound(track, 1.5f, Pal().outlineVar);
    track.w *= std::clamp(m_fraction.value(), 0.f, 1.f);
    if (track.w > 0) p.fillRound(track, 1.5f, Pal().primary);
    paintChildren(p);
    p.popOpacity();
    if (running || m_presence.moving() || m_fraction.moving()) H()->requestFrameAfter(16);
  }

 private:
  static void action() {
    auto& jobs = BackgroundExports();
    if (jobs.busy()) {
      jobs.cancel();
      return;
    }
    if (jobs.offerFlac) {
      auto next = jobs.options;
      auto const name = next.destination.stem().wstring() + L".flac";
      auto const destination = PickAudioDestination(H()->hwnd(), name, L"flac");
      if (destination.empty()) return;
      next.destination = destination;
      next.format = vw::ExportFormat::Flac;
      jobs.start(std::move(next));
    } else if (jobs.state == ExportJobs::State::Saved)
      ShowTrackInExplorer(vw::PathToUtf8(jobs.result.path));
  }
  uint64_t m_dismissed = 0, m_seen = 0;
  AnimatedFloat m_presence{0}, m_fraction{0};
  std::shared_ptr<IconButton> m_action, m_close;
};
std::weak_ptr<ExportStrip>& Current() {
  static std::weak_ptr<ExportStrip> value;
  return value;
}
}  // namespace
std::shared_ptr<Widget> MakeExportProgressStrip() {
  auto strip = std::make_shared<ExportStrip>();
  Current() = strip;
  return strip;
}
void TickBackgroundExports() {
  auto& jobs = BackgroundExports();
  jobs.poll();
  if (auto const strip = Current().lock()) strip->refresh();
}
}  // namespace cr
