// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/NowPlaying.h"
#include "util/Counts.h"
#include "util/I18n.h"
namespace cr::now_playing_detail {
class QueueGrip : public Widget {
 public:
  bool directTouch() const override { return true; }
  void beginMove() {
    m_move = true;
    a11y.description = Tr(L"Move mode: Up or Down to reorder. Press again to finish.");
    invalidate();
  }
  QueueGrip() {
    focusable = true;
    a11y.role = Role::Button;
    a11y.name = Tr(L"Reorder queue item");
    a11y.description = Tr(L"Drag to reorder, or use Alt+Up and Alt+Down.");
    tooltip = Tr(L"Drag to reorder");
  }
  void paint(Painter& painter) override {
    float const hoverAmount = m_hover.value();
    Color const ink =
        m_move ? Pal().primary : WithAlpha(Pal().textDim, 0.25f + 0.65f * hoverAmount);
    for (int line = 0; line < 3; ++line)
      painter.fillRound(Rect{.x = (m_bounds.w - 16) / 2,
                             .y = m_bounds.h / 2 - 5 + static_cast<float>(line) * 5,
                             .w = 16,
                             .h = 1.8f},
                        0.9f, ink);
    if (H()->focus() == this && H()->focusVisible())
      painter.strokeRound(localBounds(), 8, 2, Pal().primary);
  }
  bool pointer(const PointerEvent& event) override {
    if (event.type == PointerEvent::Down && event.button == 1) H()->setFocus(this);
    return onPointer && onPointer(event);
  }
  bool key(const KeyEvent& event) override {
    if (event.vk == VK_RETURN || event.vk == VK_SPACE) {
      m_move = !m_move;
      a11y.description = m_move ? Tr(L"Move mode: Up or Down to reorder. Press again to finish.")
                                : Tr(L"Drag to reorder, or activate to enter Move mode.");
      invalidate();
      return true;
    }
    if (event.vk == VK_ESCAPE && m_move) {
      m_move = false;
      invalidate();
      return true;
    }
    if ((event.alt || m_move) && (event.vk == VK_UP || event.vk == VK_DOWN)) {
      if (onStep) onStep(event.vk == VK_UP ? -1 : 1);
      return true;
    }
    return false;
  }
  void focusChanged(bool focused) override {
    if (!focused) m_move = false;
    invalidate();
  }
  void resetInteraction() override {
    m_hover.set(0);
    m_move = false;
  }
  void hover(bool on) override {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_SIZENS : IDC_ARROW);
    invalidate();
  }
  std::function<bool(const PointerEvent&)> onPointer;
  std::function<void(int)> onStep;

 private:
  bool m_move = false;
  AnimatedFloat m_hover{0};
};

class QueueCountLabel : public Label {
 public:
  explicit QueueCountLabel(const TextStyle& style) : Label(L"", style) {}
  void setCount(int count, bool animate) {
    if (count == m_count) return;
    m_count = count;
    if (animate && m_ready)
      m_number.animateTo(static_cast<float>(count), 300);
    else
      m_number.set(static_cast<float>(count));
    m_ready = true;
    updateText();
  }
  void setPresence(float value) { m_presence = value; }
  void paint(Painter& painter) override {
    updateText();
    painter.pushOpacity(m_presence, localBounds());
    Label::paint(painter);
    painter.popOpacity();
    if (m_number.moving()) {
      invalidateLayout();
      invalidate();
    }
  }

 private:
  void updateText() {
    int const number = static_cast<int>(std::round(m_number.value()));
    setText(SongCountW(static_cast<size_t>(std::max(0, number))));
  }
  float m_presence = 1;
  AnimatedFloat m_number{0};
  int m_count = -1;
  bool m_ready = false;
};
class QueueClearButton : public IconButton {
 public:
  explicit QueueClearButton(std::function<void()> click)
      : IconButton(L"\xE74D", 16, 34, std::move(click), false, L"Segoe Fluent Icons") {
    a11y.name = tooltip = Tr(L"Clear Upcoming");
  }
};

}  // namespace cr::now_playing_detail
