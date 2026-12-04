#pragma once
#include "ui/NowPlaying.h"
namespace cr::now_playing_detail {
class QueueGrip : public Widget {
 public:
  QueueGrip() {
    focusable = true;
    a11y.role = Role::Button;
    a11y.name = L"Reorder queue item";
    a11y.description = L"Drag to reorder, or use Alt+Up and Alt+Down.";
    tooltip = L"Drag to reorder";
  }
  void paint(Painter& painter) override {
    float const hoverAmount = m_hover.value();
    Color const ink = WithAlpha(Pal().textDim, 0.25f + 0.65f * hoverAmount);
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
    if (event.alt && (event.vk == VK_UP || event.vk == VK_DOWN)) {
      if (onStep) onStep(event.vk == VK_UP ? -1 : 1);
      return true;
    }
    return false;
  }
  void focusChanged(bool) override { invalidate(); }
  void hover(bool on) override {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_SIZENS : IDC_ARROW);
    invalidate();
  }
  std::function<bool(const PointerEvent&)> onPointer;
  std::function<void(int)> onStep;

 private:
  AnimatedFloat m_hover{0};
};

class QueueClearButton : public Button {
 public:
  explicit QueueClearButton(std::function<void()> click)
      : Button(L"\u2003 Clear upcoming", std::move(click)) {
    a11y.name = L"Clear upcoming";
  }
  void paint(Painter& painter) override {
    Button::paint(painter);
    TextStyle glyph;
    glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                    : L"Segoe MDL2 Assets";
    glyph.size = 14;
    glyph.trim = false;
    auto const layout = painter.text().layout(L"\xE74D", glyph, 20);
    DWRITE_TEXT_METRICS metrics{};
    layout->GetMetrics(&metrics);
    painter.drawText(layout.Get(), Point{.x = 12, .y = (m_bounds.h - metrics.height) / 2},
                     Pal().textDim);
  }
};

}  // namespace cr::now_playing_detail
