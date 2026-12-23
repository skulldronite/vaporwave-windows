// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "core/App.h"
#include "ui/AccentRoles.h"
#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/NowPlaying.h"
#include "ui/Shell.h"
#include "ui/TextInput.h"
#include "ui/VisualizerTuning.h"
#include "util/I18n.h"

namespace cr {
class NavButton : public Widget {
 public:
  NavButton(std::wstring glyph, std::wstring label, std::function<void()> onClick)
      : onClick(std::move(onClick)), m_glyph(std::move(glyph)), m_label(std::move(label)) {
    focusable = true;
    height = 44;
    a11y.role = Role::Button;
    a11y.name = m_label;
  }
  Size measure(Size avail) override { return Size{.w = avail.w, .h = 44}; }
  void setSelected(bool on) {
    if (on != m_selected) {
      m_selected = on;
      m_sel.animateTo(on ? 1.0f : 0.0f, 160);
      invalidate();
    }
  }
  void setCompact(bool compact) {
    if (m_compact == compact) return;
    m_compact = compact;
    tooltip = compact ? m_label : L"";
    invalidate();
  }
  void paint(Painter& p) override {
    const Palette& pal = Pal();
    Rect const r = localBounds();
    const float hv = m_hover.value(), sv = m_sel.value();
    Color const selectedInk = NavigationInk(pal);
    Color const tint =
        pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1};
    p.fillRound(r, 14, WithAlpha(tint, 0.06f * hv * (1 - sv)));
    p.fillRound(r, 14, WithAlpha(pal.primary, (pal.highContrast ? 1 : pal.primarySoft.a) * sv));
    if (m_kbFocus) p.strokeRound(r, 14, 2, pal.highContrast ? pal.text : selectedInk);
    TextStyle ic;
    ic.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                 : L"Segoe MDL2 Assets";
    ic.size = 17;
    ic.trim = false;
    ic.align = m_compact ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING;
    auto const g = p.text().layout(m_glyph, ic, 28, 28);
    p.drawText(g.Get(), Point{.x = m_compact ? (r.w - 28) / 2 : 16, .y = 12},
               Mix(pal.textDim, selectedInk, sv));
    if (!m_compact) {
      TextStyle ts;
      ts.size = 14.5f;
      ts.weight = 500;
      auto const l = p.text().layout(m_label, ts, r.w - 64);
      DWRITE_TEXT_METRICS tm{};
      l->GetMetrics(&tm);
      p.drawText(l.Get(), Point{.x = 52, .y = (r.h - tm.height) / 2},
                 Mix(pal.text, selectedInk, sv));
    }
    // the accent bar on the left edge of the selected row
    if (sv > 0.01f)
      p.fillRound(Rect{.x = 0, .y = r.h / 2 - 11 * sv, .w = 3, .h = 22 * sv}, 1.5f, selectedInk);
  }
  bool pointer(const PointerEvent& e) override {
    if (e.type == PointerEvent::Down && e.button == 1) {
      H()->setFocus(this);
      return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
      if (onClick) onClick();
      return true;
    }
    return false;
  }
  void hover(bool on) override {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
  }
  bool key(const KeyEvent& e) override {
    if (e.vk == VK_RETURN || e.vk == VK_SPACE) {
      if (onClick) onClick();
      return true;
    }
    return false;
  }
  void focusChanged(bool f) override {
    m_kbFocus = f && H()->focusVisible();
    invalidate();
  }
  bool invokable() const override { return true; }
  void invoke() override {
    if (onClick) onClick();
  }
  std::function<void()> onClick;

 private:
  std::wstring m_glyph, m_label;
  bool m_selected = false, m_kbFocus = false, m_compact = false;
  AnimatedFloat m_hover{0}, m_sel{0};
};

// The breakpoint uses the full body width in logical pixels, before the sidebar consumes its share.
class ShellBody : public Stack {
 public:
  ShellBody(std::shared_ptr<Stack> sidebar, std::shared_ptr<Label> heading,
            std::shared_ptr<Widget> tuning, std::function<int()> showTuning,
            std::function<bool()> effectsShown)
      : Stack(false),
        m_sidebar(std::move(sidebar)),
        m_heading(std::move(heading)),
        m_tuning(std::move(tuning)),
        m_showTuning(std::move(showTuning)),
        m_effectsShown(std::move(effectsShown)) {
    flex = 1;
    cross = Align::Stretch;
    add(m_sidebar);
  }
  Size measure(Size avail) override {
    adapt(avail.w);
    return Stack::measure(avail);
  }
  void arrange(Rect rect) override {
    adapt(rect.w);
    Stack::arrange(rect);
  }

 private:
  void adapt(float availableWidth) {
    bool const tuning = PresentVisualizerTuner(*m_tuning, m_showTuning() != 0);
    bool const compact = availableWidth < 1120 && !tuning && !m_effectsShown();
    m_sidebar->width = compact ? 76.0f : 232.0f;
    m_sidebar->padding = Insets(12, 8, 8, 12);
    for (auto const& child : m_sidebar->children()) {
      if (auto* button = dynamic_cast<NavButton*>(child.get())) {
        button->visible = !tuning;
        button->setCompact(compact);
      } else
        child->visible = child == m_tuning ? tuning : !tuning;
    }
    m_heading->visible = !compact && !tuning;
  }
  std::shared_ptr<Stack> m_sidebar;
  std::shared_ptr<Label> m_heading;
  std::shared_ptr<Widget> m_tuning;
  std::function<int()> m_showTuning;
  std::function<bool()> m_effectsShown;
};

// the page area
// WinUI reference: outgoing fade90ms, then fade220ms with a14px/260ms rise.
class PageHost : public Widget {
 public:
  explicit PageHost(Shell* s) : m_shell(s) {
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Content");
  }
  void paint(Painter& p) override {
    Rect const r = localBounds();
    p.fillRound(r, 20, Pal().container);
    float const elapsed = m_shell->m_transition.value() * (m_shell->m_outgoing ? 350.0f : 260.0f);
    bool const outgoing = m_shell->m_transitionFrom && elapsed < 90;
    float const incoming = std::max(0.0f, elapsed - (m_shell->m_outgoing ? 90.0f : 0.0f));
    float const alpha = outgoing ? 1 - EaseFastOutSlowIn(elapsed / 90)
                                 : EaseFastOutSlowIn(std::min(1.0f, incoming / 220));
    float const y = outgoing ? 0 : 14 * (1 - EaseFastOutSlowIn(std::min(1.0f, incoming / 260)));
    Page* page = outgoing ? m_shell->m_transitionFrom.get() : m_shell->m_current;
    p.pushClip(r);
    if (alpha < 0.999f) p.pushOpacity(alpha, r);
    p.save();
    p.translate(0, y);
    if (page != nullptr) page->paint(p);
    p.restore();
    if (alpha < 0.999f) p.popOpacity();
    p.popClip();
  }
  Widget* hitTest(Point local) override {
    if (!localBounds().contains(local)) return nullptr;
    float const elapsed = m_shell->m_transition.value() * (m_shell->m_outgoing ? 350.0f : 260.0f);
    if (m_shell->m_transitionFrom && elapsed < 90) return this;
    float const incoming = std::max(0.0f, elapsed - (m_shell->m_outgoing ? 90.0f : 0.0f));
    local.y -= 14 * (1 - EaseFastOutSlowIn(std::min(1.0f, incoming / 260)));
    return Widget::hitTest(local);
  }
  void arrange(Rect r) override {
    Widget::arrange(r);
    if (m_shell->m_transitionFrom) m_shell->m_transitionFrom->arrange(Rect{.w = r.w, .h = r.h});
  }

 private:
  Shell* m_shell;
};

}  // namespace cr
