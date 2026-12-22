// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "util/I18n.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace cr {
namespace {
class MenuWidget;
class MenuRow : public Widget {
 public:
  MenuRow(MenuWidget& owner, MenuItem menuItem, size_t index, bool compact, bool mirrored);
  Size measure(Size avail) override {
    return Size{.w = avail.w, .h = m_item.separator ? 9.0f : 36.0f};
  }
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  bool key(const KeyEvent& e) override;
  bool invokable() const override { return m_item.enabled && !m_item.separator; }
  void invoke() override;
  void focusChanged(bool focused) override;
  const MenuItem& item() const { return m_item; }
  bool hot = false;

 private:
  MenuWidget& m_owner;
  MenuItem m_item;
  size_t m_index;
  bool m_compact, m_mirrored;
};

class MenuWidget : public ScrollView {
 public:
  explicit MenuWidget(const std::vector<MenuItem>& items, std::weak_ptr<MenuWidget> parent = {},
                      MenuOptions options = {})
      : m_parentMenu(std::move(parent)), m_options(std::move(options)) {
    reserveScrollbar = false;
    a11y.role = Role::Menu;
    a11y.name = Tr(L"Menu");
    auto const stack = std::make_shared<Stack>(true);
    stack->cross = Align::Stretch;
    stack->padding = Insets(4);
    for (auto const& item : items) {
      auto const row = std::make_shared<MenuRow>(*this, item, m_rows.size(),
                                                  m_options.compact, m_options.mirrored);
      m_rows.push_back(row);
      stack->add(row);
    }
    setContent(stack);
    m_pointer = cursorPosition();
  }
  void popupClosed() override {
    if (auto callback = std::exchange(m_options.onClose, {})) callback();
  }
  Size measure(Size avail) override {
    TextStyle style;
    style.size = 14;
    float menuWidth = m_options.compact ? 112.0f : 180.0f, menuHeight = 8;
    for (auto const& row : m_rows) {
      auto const& item = row->item();
      menuHeight += item.separator ? 9.0f : 36.0f;
      if (item.separator) continue;
      auto const label = H()->text().measure(item.label, style);
      auto const hint = H()->text().measure(item.shortcut, style);
      menuWidth = std::max(menuWidth, label.widthIncludingTrailingWhitespace +
                                          hint.widthIncludingTrailingWhitespace +
                                          (m_options.compact ? 52.0f : 96.0f));
    }
    return Size{.w = std::min({menuWidth, 380.0f, avail.w - 16}),
                .h = std::min(menuHeight, avail.h - 16)};
  }
  void paint(Painter& p) override {
    p.fillRound(localBounds(), 14, Pal().highest);
    p.strokeRound(localBounds(), 14, 1, WithAlpha(Pal().outlineVar, 0.8f));
    ScrollView::paint(p);
  }
  void select(size_t index, bool focus, bool reveal) {
    if (index >= m_rows.size() || !m_rows[index]->invokable()) return;
    if (index != m_hot) {
      H()->closePopupsAfter(this);
      m_child.reset();
      if (m_hot < m_rows.size()) m_rows[m_hot]->hot = false;
      m_hot = index;
      m_rows[index]->hot = true;
    }
    if (reveal) {
      Rect const row = m_rows[index]->bounds();
      if (row.y < offset())
        scrollTo(row.y, false);
      else if (row.y + row.h > offset() + bounds().h)
        scrollTo(row.y + row.h - bounds().h, false);
    }
    if (focus) H()->setFocus(m_rows[index].get());
    invalidate();
  }
  void activate(size_t index, bool keyboard) {
    if (index >= m_rows.size() || !m_rows[index]->invokable()) return;
    select(index, true, keyboard);
    auto const& item = m_rows[index]->item();
    if (!item.children.empty()) {
      if (auto const child = m_child.lock()) {
        if (keyboard) child->first();
        return;
      }
      auto const self = std::static_pointer_cast<MenuWidget>(shared_from_this());
      auto const child = std::make_shared<MenuWidget>(item.children, self);
      RECT client{};
      GetClientRect(H()->hwnd(), &client);
      Size const available{.w = static_cast<float>(client.right) / H()->scale(),
                           .h = static_cast<float>(client.bottom) / H()->scale()};
      Size const size = child->desired(available);
      Point at = toWindow(Point{.x = bounds().w - 4, .y = m_rows[index]->bounds().y - offset()});
      if (at.x + size.w > available.w - 8) at.x = bounds().x - size.w + 4;
      H()->showPopup(child, at, false);
      m_child = child;
      if (keyboard) child->first();
      UiaStructureChanged();
      return;
    }
    auto const callback = item.onClick;
    H()->closePopups();
    if (callback) callback();
  }
  void point(size_t index) {
    Point const position = cursorPosition();
    bool const moved = position.x != m_pointer.x || position.y != m_pointer.y;
    m_pointer = position;
    if (m_keyboard && !moved) return;
    m_keyboard = false;
    select(index, true, false);
    if (!m_rows[index]->item().children.empty()) activate(index, false);
  }
  bool pointer(const PointerEvent& e) override {
    if (e.type == PointerEvent::Wheel) {
      H()->closePopupsAfter(this);
      m_child.reset();
    }
    return ScrollView::pointer(e);
  }
  void first() {
    m_keyboard = true;
    step(1, true);
  }
  bool key(const KeyEvent& e) override {
    m_keyboard = true;
    m_pointer = cursorPosition();
    if (e.vk == VK_DOWN || e.vk == VK_UP) {
      step(e.vk == VK_DOWN ? 1 : -1, false);
      return true;
    }
    if (e.vk == VK_HOME || e.vk == VK_END) {
      step(e.vk == VK_HOME ? 1 : -1, true);
      return true;
    }
    if (e.vk == VK_RETURN || e.vk == VK_SPACE || e.vk == VK_RIGHT) {
      if (m_hot < m_rows.size() && (e.vk != VK_RIGHT || !m_rows[m_hot]->item().children.empty()))
        activate(m_hot, true);
      return true;
    }
    if (e.vk == VK_LEFT || e.vk == VK_ESCAPE) {
      if (auto const parent = m_parentMenu.lock()) {
        H()->closePopupsAfter(parent.get());
        parent->m_child.reset();
        UiaStructureChanged();
        return true;
      }
      if (e.vk == VK_ESCAPE) {
        H()->closePopups();
        return true;
      }
    }
    return true;  // menu input must not trigger playback shortcuts behind it
  }

 private:
  static Point cursorPosition() {
    POINT cursor{};
    GetCursorPos(&cursor);
    ScreenToClient(H()->hwnd(), &cursor);
    return Point{.x = static_cast<float>(cursor.x) / H()->scale(),
                 .y = static_cast<float>(cursor.y) / H()->scale()};
  }
  void step(int direction, bool edge) {
    int const count = static_cast<int>(m_rows.size());
    if (count == 0) return;
    int index = direction > 0 ? -1 : 0;
    if (!edge && m_hot < m_rows.size()) index = static_cast<int>(m_hot);
    for (int n = 0; n < count; ++n) {
      index = (index + direction + count) % count;
      if (m_rows[static_cast<size_t>(index)]->invokable()) {
        select(static_cast<size_t>(index), true, true);
        return;
      }
    }
  }
  std::vector<std::shared_ptr<MenuRow>> m_rows;
  size_t m_hot = std::numeric_limits<size_t>::max();
  std::weak_ptr<MenuWidget> m_parentMenu, m_child;
  Point m_pointer;
  bool m_keyboard = false;
  MenuOptions m_options;
};

MenuRow::MenuRow(MenuWidget& owner, MenuItem menuItem, size_t index, bool compact, bool mirrored)
    : m_owner(owner), m_item(std::move(menuItem)), m_index(index), m_compact(compact),
      m_mirrored(mirrored) {
  a11y.role = m_item.separator ? Role::None : Role::MenuItem;
  a11y.name = m_item.label;
  a11y.enabled = m_item.enabled;
  a11y.description = m_item.children.empty() ? m_item.shortcut : Tr(L"Opens submenu");
  focusable = m_item.enabled && !m_item.separator;
  tooltip = m_item.children.empty() ? m_item.label : Fmt(L"{} (opens submenu)", m_item.label);
}
void MenuRow::paint(Painter& p) {
  Rect const r = localBounds();
  auto const& entry = m_item;
  if (entry.separator) {
    p.fillRect(Rect{.x = 10, .y = 4, .w = r.w - 20, .h = 1}, WithAlpha(Pal().outline, 0.35f));
    return;
  }
  if (hot && entry.enabled) p.fillRound(r, 9, Pal().hover);
  TextStyle text;
  text.size = 14;
  TextStyle glyph;
  glyph.family = L"Vaporwave Icons";
  if (entry.systemIcon)
    glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                    : L"Segoe MDL2 Assets";
  glyph.size = entry.systemIcon ? 16.0f : 18.0f;
  glyph.trim = false;
  Color const fg = entry.enabled ? Pal().text : WithAlpha(Pal().text, 0.4f);
  auto const icon = p.text().layout(entry.glyph, entry.glyph.empty() ? text : glyph, 24, 24);
  p.drawText(icon.Get(), Point{.x = 12, .y = 8}, entry.checked ? Pal().primary : fg);
  float const hintWidth =
      entry.shortcut.empty()
          ? 0
          : H()->text().measure(entry.shortcut, text).widthIncludingTrailingWhitespace + 20;
  if (m_mirrored) text.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
  float const labelX = m_mirrored ? 32.0f : (m_compact ? 12.0f : 40.0f);
  auto const label = p.text().layout(
      entry.label, text, std::max(1.0f, r.w - labelX - (m_mirrored ? 12 : 24) - hintWidth), 36);
  DWRITE_TEXT_METRICS metrics{};
  label->GetMetrics(&metrics);
  p.drawText(label.Get(), Point{.x = labelX, .y = (36 - metrics.height) / 2},
             entry.checked ? Pal().primary : fg);
  if (entry.checked) {
    TextStyle checkStyle = text;
    checkStyle.align = DWRITE_TEXT_ALIGNMENT_LEADING;
    auto const check = p.text().layout(L"✓", checkStyle, 20, 24);
    p.drawText(check.Get(), Point{.x = m_mirrored ? 8.0f : r.w - hintWidth - 24,
                            .y = (36 - metrics.height) / 2},
               Pal().primary);
  }
  if (!entry.children.empty() || !entry.shortcut.empty()) {
    TextStyle hint = text;
    hint.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
    auto const value =
        p.text().layout(entry.children.empty() ? entry.shortcut : L"›", hint, r.w - 16, 36);
    p.drawText(value.Get(), Point{.x = 4, .y = (36 - metrics.height) / 2}, Pal().textDim);
  }
}
bool MenuRow::pointer(const PointerEvent& e) {
  if (e.type == PointerEvent::Wheel) return false;
  if (e.type == PointerEvent::Move && invokable()) m_owner.point(m_index);
  if (e.type == PointerEvent::Down && e.button == 1) {
    m_owner.select(m_index, true, false);
    return true;
  }
  if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
    m_owner.activate(m_index, false);
    return true;
  }
  return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
}
void MenuRow::hover(bool on) {
  if (!on || !invokable()) return;
  m_owner.point(m_index);
}
bool MenuRow::key(const KeyEvent& e) {
  return m_owner.key(e);
}
void MenuRow::invoke() {
  m_owner.activate(m_index, true);
}
void MenuRow::focusChanged(bool focused) {
  if (focused) m_owner.select(m_index, false, true);
}
}  // namespace

void ShowMenu(const std::vector<MenuItem>& items, Point at, MenuOptions options) {
  bool const alignRight = options.alignRight;
  auto const menu = std::make_shared<MenuWidget>(items, std::weak_ptr<MenuWidget>{},
                                                  std::move(options));
  if (alignRight) {
    RECT client{};
    GetClientRect(H()->hwnd(), &client);
    at.x -= menu->desired(Size{.w = static_cast<float>(client.right) / H()->scale(),
                                .h = static_cast<float>(client.bottom) / H()->scale()}).w;
    at.x = std::max(8.0f, at.x);
  }
  H()->showPopup(menu, at, false);
  menu->first();
  UiaStructureChanged();
}
}  // namespace cr
