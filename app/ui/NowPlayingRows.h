// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once

#include "core/App.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"
#include "ui/QueueRowControls.h"
#include "util/I18n.h"

namespace cr::now_playing_detail {

Color& Accent();

// Cover and names on the left, remove and drag handle on the right.
class QueueRow : public Widget {
 public:
  QueueRow() : m_img(std::make_shared<ImageView>(8.0f)) {
    m_img->placeholder = mat::MusicNote;
    TextStyle title;
    title.size = 14;
    title.weight = 600;
    TextStyle subtitle;
    subtitle.size = 12.5f;
    m_title = std::make_shared<Label>(L"", title);
    m_sub = std::make_shared<Label>(L"", subtitle, true);
    m_remove = std::make_shared<IconButton>(
        L"\xE711", 12.0f, 32.0f,
        [this] {
          if (onRemove) onRemove(m_pos);
        },
        false, L"Segoe Fluent Icons");
    m_remove->a11y.name = Tr(L"Remove from queue");
    m_remove->tooltip = Tr(L"Remove from queue");
    m_grip = std::make_shared<QueueGrip>();
    m_grip->onPointer = [this](const PointerEvent& event) {
      PointerEvent forwarded = event;
      forwarded.pos.x += m_grip->bounds().x;
      forwarded.pos.y += m_grip->bounds().y;
      return pointer(forwarded);
    };
    m_grip->onStep = [this](int step) {
      auto const callback = controllerStep;
      if (callback)
        callback(m_pos, step);
      else if (dragEnd)
        dragEnd(m_pos, static_cast<float>(step) * 58);
    };
    for (auto const& child :
         std::initializer_list<std::shared_ptr<Widget>>{m_img, m_title, m_sub, m_remove, m_grip})
      add(child);
    a11y.role = Role::ListItem;
    focusable = true;
  }
  void arrange(Rect rect) override {
    m_bounds = rect;
    m_img->arrange(Rect{.x = 10, .y = 8, .w = 40, .h = 40});
    float const textWidth = std::max(1.0f, rect.w - 150);
    m_title->arrange(Rect{.x = 62, .y = 8, .w = textWidth, .h = 20});
    m_sub->arrange(Rect{.x = 62, .y = 29, .w = textWidth, .h = 18});
    m_remove->arrange(Rect{.x = rect.w - 80, .y = 12, .w = 32, .h = 32});
    m_grip->arrange(Rect{.x = rect.w - 40, .y = 8, .w = 32, .h = 40});
  }
  void paint(Painter& painter) override {
    const Palette& palette = Pal();
    // The cover accent animates after a track change, independently of queue rebinding.
    m_current = HasCtl() && Ctl().hasCur && m_pos == Ctl().queue.current();
    Color const highlight = Accent().r >= 0 ? Accent() : palette.primary;
    Color const ink = m_current ? highlight : palette.text;
    if (ink.r != m_ink.r || ink.g != m_ink.g || ink.b != m_ink.b || ink.a != m_ink.a) {
      m_ink = ink;
      m_title->setColor(ink);
    }
    float const hoverAmount = m_hover.value();
    float const lift = m_dragging ? 1.0f : m_lift.value();
    painter.save();
    painter.translate(0, offset());
    Rect const rect = localBounds();
    if (lift > 0.01f) {  // a held song is solid, so the songs it passes never show through
      painter.fillRound(Rect{.x = -2, .y = -2, .w = rect.w + 4, .h = rect.h + 4}, 14,
                        Color{.r = 0, .g = 0, .b = 0, .a = 0.25f * lift});
      painter.fillRound(rect, 12, WithAlpha(palette.surface, lift));
      painter.fillRound(rect, 12, WithAlpha(palette.highest, lift));
    } else if (m_current) {
      painter.fillRound(rect, 12, WithAlpha(highlight, palette.primaryFaint.a));
    } else if (hoverAmount > 0.01f) {
      Color const tint = palette.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1}
                                      : Color{.r = 0, .g = 0, .b = 0, .a = 1};
      painter.fillRound(rect, 12, WithAlpha(tint, 0.06f * hoverAmount));
    }
    if (H()->focus() == this && H()->focusVisible())
      painter.strokeRound(rect, 12, 2, palette.primary);
    float presence = H()->focus() == m_remove.get() ? 1.0f : hoverAmount;
    if (m_dragging) presence = 0;
    m_remove->setPresence(presence);
    paintChildren(painter);
    painter.restore();
  }
  // How far this row is drawn from its place in the list.
  float offset() const { return m_dragging ? m_dy : m_shift.value(); }
  // Slides out of the way of a held song (or back).
  void shiftTo(float distance) {
    if (m_shift.target() == distance) return;
    m_shift.animateTo(distance, 160);
    invalidate();
  }
  // Makes the drawn place the real one, so the list can animate on from where the eye last saw it.
  void commitOffset() {
    setPosition(m_bounds.x, m_bounds.y + offset());
    m_shift.set(0);
    m_dy = 0;
  }
  // Lets go of a held song: it glides from where it was held to its own place.
  void release() {
    m_shift.set(offset());
    m_dragging = false;
    m_shift.animateTo(0, 180);
  }
  // The moved song stays solid until it has reached its new place.
  void settle() {
    m_lift.set(1);
    m_lift.animateTo(0, 260, EaseLinear);
  }
  bool pointer(const PointerEvent& event) override {
    if (event.type == PointerEvent::Leave) {
      m_pressed = false;
      if (m_dragging) {
        m_dragging = false;
        m_dy = 0;
        H()->capture(nullptr);
        if (dragMove) dragMove(m_pos, 0);  // the others slide back
        invalidate();
      }
      return true;
    }
    if (m_dragging) {
      if (event.type == PointerEvent::Move) {
        m_dy = event.pos.y - m_grabY;
        invalidate();
        if (dragMove) dragMove(m_pos, m_dy);
      } else if (event.type == PointerEvent::Up) {
        H()->capture(nullptr);
        invalidate();
        if (dragEnd) dragEnd(m_pos, m_dy);
        m_dragging = false;
        m_dy = 0;
      }
      return true;
    }
    if (event.type == PointerEvent::Down && event.button == 1) {
      if (m_grip->bounds().contains(event.pos)) {
        m_dragging = true;
        m_grabY = event.pos.y;
        m_dy = 0;
        H()->capture(this);
      } else {
        m_pressed = true;
        H()->setFocus(this);
      }
      invalidate();
      return true;
    }
    if (event.type == PointerEvent::Up && event.button == 1 && m_pressed) {
      m_pressed = false;
      if (localBounds().contains(event.pos) && onPlay) onPlay(m_pos);
      return true;
    }
    return false;
  }
  bool key(const KeyEvent& event) override {
    if (event.vk == VK_RETURN || event.vk == VK_SPACE) {
      invoke();
      return true;
    }
    return false;
  }
  void focusChanged(bool) override { invalidate(); }
  bool invokable() const override { return static_cast<bool>(onPlay); }
  void invoke() override {
    if (onPlay) onPlay(m_pos);
  }
  void resetInteraction() override {
    m_hover.set(0);
    m_pressed = m_dragging = false;
    m_dy = 0;
    m_shift.set(0);
  }
  void hover(bool on) override {
    if (!on) m_pressed = false;
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    invalidate();
  }
  void setData(int position, const vw::Track* track, bool current) {
    if (m_dragging) H()->capture(nullptr);
    if (position != m_pos) m_lift.set(0);
    m_shift.set(0);
    m_pos = position;
    m_current = current;
    ItemData data;
    if (track != nullptr) {
      m_title->setTextNoLayout(Wide(track->title));
      m_sub->setTextNoLayout(Wide(track->artist));
      FillCover(data, *track, 96);
      a11y.name = Wide(track->title) + L", " + Wide(track->artist);
    } else {
      m_title->setTextNoLayout(Tr(L"(missing file)"));
      m_sub->setTextNoLayout(L"");
      a11y.name = Tr(L"(missing file)");
    }
    m_img->noArt = data.imageKey.empty();
    m_img->setBitmap(nullptr);
    m_dragging = m_pressed = false;
    m_dy = 0;
    int const token = ++m_token;
    if (!data.imageKey.empty()) {
      std::weak_ptr<ImageView> const image = m_img;
      std::string const imageKey = data.imageKey;
      if (auto const bitmap = H()->images().peek(imageKey)) {
        m_img->setBitmap(bitmap);
      } else {
        std::weak_ptr<QueueRow> const self = std::static_pointer_cast<QueueRow>(shared_from_this());
        auto const requestedKey = std::make_shared<const std::string>(imageKey);
        H()->images().request(imageKey, data.imageLoader, [self, image, requestedKey, token] {
          auto const row = self.lock();
          if (row && row->m_token == token)
            if (auto const view = image.lock()) view->setBitmap(H()->images().peek(*requestedKey));
        });
      }
    }
    invalidate();
  }
  void focusMoveGrip() {
    H()->setFocus(m_grip.get());
    m_grip->beginMove();
  }
  std::function<void(int, int)> controllerStep;
  std::function<void(int)> onPlay, onRemove;
  std::function<void(int, float)> dragMove, dragEnd;

 private:
  std::shared_ptr<ImageView> m_img;
  std::shared_ptr<Label> m_title, m_sub;
  std::shared_ptr<IconButton> m_remove;
  std::shared_ptr<QueueGrip> m_grip;
  AnimatedFloat m_hover{0}, m_shift{0}, m_lift{0};
  Color m_ink{.r = -1};
  int m_pos = 0, m_token = 0;
  float m_dy = 0, m_grabY = 0;
  bool m_current = false, m_dragging = false, m_pressed = false;
};

}  // namespace cr::now_playing_detail
