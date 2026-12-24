// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Cards.h"
#include "ui/Icons.h"
#include "util/I18n.h"

#include <algorithm>
#include <utility>

namespace cr {

class CoverCard::PlayButton final : public IconButton {
 public:
  PlayButton() : IconButton(icon::Play, 18, 44, nullptr, true, L"Segoe Fluent Icons") {}
  void reveal(bool on) {
    m_overCard = on;
    updateFade();
  }
  void resetInteraction() override {
    IconButton::resetInteraction();
    m_overCard = false;
    m_opacity.set(0);
  }
  void reset() {
    setEnabled(false);
    setEnabled(true);
    updateFade();
  }
  void focusChanged(bool focused) override {
    IconButton::focusChanged(focused);
    updateFade();
  }
  void paint(Painter& p) override {
    p.pushOpacity(m_opacity.value(), localBounds().inflated(6));
    IconButton::paint(p);
    p.popOpacity();
  }
  bool pointer(const PointerEvent& e) override {
    if (e.button == 2) return false;  // The card's context menu also works over its Play button.
    return IconButton::pointer(e);
  }
  bool key(const KeyEvent& e) override {
    if (e.vk == VK_APPS || (e.vk == VK_F10 && e.shift)) return parent()->key(e);
    return IconButton::key(e);
  }

 private:
  void updateFade() {
    bool const focused = H()->focusVisible() && (H()->focus() == this || H()->focus() == parent());
    float const target = m_overCard || focused ? 1.0f : 0.0f;
    if (m_opacity.target() != target) m_opacity.animateTo(target, 140);
    invalidate();
  }
  bool m_overCard = false;
  AnimatedFloat m_opacity{0};
};

CoverCard::CoverCard(bool circle) : m_img(std::make_shared<ImageView>(14.0f)) {
  m_img->circle = circle;
  TextStyle t;
  t.size = 14;
  t.weight = 600;
  if (circle) t.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  TextStyle s;
  s.size = 12.5f;
  if (circle) s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  m_title = std::make_shared<Label>(L"", t);
  m_sub = std::make_shared<Label>(L"", s, true);
  m_play = std::make_shared<PlayButton>();
  m_play->visible = false;
  add(m_img);
  add(m_title);
  add(m_sub);
  add(m_play);
  a11y.role = Role::ListItem;
  focusable = true;
}

void CoverCard::arrange(Rect r) {
  m_bounds = r;
  float const pad = 10;
  float const side = std::max(10.0f, r.w - 2 * pad);
  m_img->arrange(Rect{.x = pad, .y = pad, .w = side, .h = side});
  m_title->arrange(Rect{.x = pad, .y = pad + side + 10, .w = side, .h = 20});
  m_sub->arrange(Rect{.x = pad, .y = pad + side + 30, .w = side, .h = 18});
  m_play->arrange(Rect{.x = pad + (side - 44) / 2, .y = pad + (side - 44) / 2, .w = 44, .h = 44});
}

void CoverCard::paint(Painter& p) {
  float const hv = m_hover.value();
  if (hv > 0.01f)
    p.fillRound(localBounds(), 18,
                WithAlpha(Pal().dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1}
                                     : Color{.r = 0, .g = 0, .b = 0, .a = 1},
                          0.08f * hv));
  if (H()->focus() == this && H()->focusVisible())
    p.strokeRound(Rect{.x = 2, .y = 2, .w = m_bounds.w - 4, .h = m_bounds.h - 4}, 18, 2,
                  Pal().primary);
  paintChildren(p);
}

void CoverCard::hover(bool on) {
  m_hover.animateTo(on ? 1.0f : 0.0f, 110);
  m_play->reveal(on);
  invalidate();
}

void CoverCard::resetInteraction() {
  m_hover.set(0);
  m_down = false;
}

void CoverCard::focusChanged(bool focused) {
  (void)focused;
  m_play->focusChanged(H()->focus() == m_play.get());
  invalidate();
}

bool CoverCard::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Leave && m_down) {
    m_down = false;
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Down && (e.button == 1 || e.button == 2)) {
    H()->setFocus(this);
    if (e.button == 1) {
      m_down = true;
      H()->capture(this);
      invalidate();
    }
    return true;
  }
  if (e.type == PointerEvent::Move && m_down) {
    invalidate();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && m_down) {
    m_down = false;
    H()->capture(nullptr);
    invalidate();
    if (localBounds().contains(e.pos) && onClick) onClick();
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 2 && localBounds().contains(e.pos) && onContext) {
    onContext(toWindow(e.pos));
    return true;
  }
  return false;
}

bool CoverCard::key(const KeyEvent& e) {
  if (e.vk == VK_RETURN || e.vk == VK_SPACE) {
    invoke();
    return true;
  }
  if ((e.vk == VK_APPS || (e.vk == VK_F10 && e.shift)) && onContext) {
    onContext(toWindow(Point{.x = 10, .y = 10}));
    return true;
  }
  return false;
}

void CoverCard::setPlayAction(std::function<void()> action) {
  m_play->onClick = std::move(action);
  m_play->visible = static_cast<bool>(m_play->onClick);
}

void CoverCard::setData(const ItemData& d) {
  if (H()->focus() == this || H()->focus() == m_play.get()) H()->setFocus(nullptr);
  if (m_down) H()->capture(nullptr);
  m_down = false;
  m_play->reset();
  m_title->setTextNoLayout(d.title);
  m_sub->setTextNoLayout(d.subtitle);
  m_play->a11y.name = Fmt(L"Play {}", d.title);
  m_play->tooltip = Fmt(L"Play {}", d.title);
  a11y.name = d.title + L", " + d.subtitle;
  m_key = d.imageKey;
  uint64_t const token = ++m_token;
  m_img->setBitmap(nullptr);
  m_img->noArt = m_key.empty();
  if (m_key.empty()) return;
  if (auto const b = H()->images().peek(m_key)) {
    m_img->setBitmap(b);
    return;
  }
  std::weak_ptr<CoverCard> const wk = std::static_pointer_cast<CoverCard>(shared_from_this());
  std::string const imageKey = m_key;
  H()->images().request(imageKey, d.imageLoader, [wk, imageKey = imageKey, token]() {
    auto const self = wk.lock();
    if (self && H() && token == self->m_token && imageKey == self->m_key)
      self->m_img->setBitmap(H()->images().peek(imageKey));
  });
}

}  // namespace cr
