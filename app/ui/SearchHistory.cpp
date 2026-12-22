// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/SearchHistory.h"

#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <algorithm>

namespace cr {
namespace {

class HistoryRemove : public IconButton {
 public:
  explicit HistoryRemove(std::function<void()> fn)
      : IconButton(icon::Close, 10, 28, std::move(fn), false, L"Segoe Fluent Icons") {
    focusable = false;
    a11y.name = Tr(L"Remove");
    tooltip = Tr(L"Remove");
  }
  bool pointer(const PointerEvent& e) override {
    if (e.button != 1) return false;
    if (e.type == PointerEvent::Down) {
      m_down = true;
      H()->capture(this);
      return true;
    }
    if (e.type == PointerEvent::Up && m_down) {
      m_down = false;
      H()->capture(nullptr);
      if (localBounds().contains(e.pos)) invoke();
      return true;
    }
    return false;
  }

 private:
  bool m_down = false;
};

class HistoryRow : public Widget {
 public:
  HistoryRow(const std::string& query, std::function<void()> pick, std::function<void()> remove)
      : m_pick(std::move(pick)) {
    height = 38;
    a11y.role = Role::ListItem;
    a11y.name = vw::Widen(query);
    TextStyle style;
    style.size = 14;
    m_text = std::make_shared<Label>(a11y.name, style);
    m_remove = std::make_shared<HistoryRemove>(std::move(remove));
    m_remove->a11y.description = a11y.name;
    add(m_text);
    add(m_remove);
  }
  void arrange(Rect r) override {
    m_bounds = r;
    m_text->arrange(Rect{.x = 38, .y = 9, .w = std::max(0.0f, r.w - 78), .h = 22});
    m_remove->arrange(Rect{.x = r.w - 34, .y = 5, .w = 28, .h = 28});
  }
  void paint(Painter& p) override {
    p.fillRound(localBounds(), 10, WithAlpha(Pal().text, 0.06f * m_hover.value()));
    TextStyle style;
    style.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons"
                                                                    : L"Segoe MDL2 Assets";
    style.size = 14;
    p.drawText(p.text().layout(icon::Recent, style, 22, 24).Get(), Point{.x = 12, .y = 11},
               Pal().textDim);
    paintChildren(p);
  }
  void hover(bool on) override {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
  }
  bool pointer(const PointerEvent& e) override {
    if (e.button != 1) return false;
    if (e.type == PointerEvent::Down) {
      m_down = true;
      H()->capture(this);
      return true;
    }
    if (e.type == PointerEvent::Up && m_down) {
      m_down = false;
      H()->capture(nullptr);
      if (localBounds().contains(e.pos)) invoke();
      return true;
    }
    return false;
  }
  bool invokable() const override { return true; }
  void invoke() override { m_pick(); }

 private:
  std::shared_ptr<Label> m_text;
  std::shared_ptr<HistoryRemove> m_remove;
  std::function<void()> m_pick;
  AnimatedFloat m_hover{0};
  bool m_down = false;
};

}  // namespace

SearchHistory::SearchHistory() : Stack(true) {
  visible = false;
  padding = Insets(6);
  spacing = 2;
  cross = Align::Stretch;
  a11y.role = Role::List;
  a11y.name = Tr(L"Recent Searches");
}

void SearchHistory::refresh(const std::vector<std::string>& history) {
  std::vector<std::string> shown;
  for (auto const& query : history) {
    if (shown.size() == 3) break;
    shown.push_back(query);
  }
  if (shown == m_shown) return;
  m_shown = shown;
  clearChildren();
  TextStyle style;
  style.size = 12;
  style.weight = 650;
  auto const head = std::make_shared<Label>(Tr(L"Recent Searches"), style, true);
  head->margin = Insets(12, 6, 12, 4);
  add(head);
  for (auto const& query : m_shown) {
    // The callback may rebuild this dropdown. Run it after the child's input/UIA invocation
    // returns.
    auto const pick = [fn = onPick, query = query] {
      H()->defer([fn = fn, query = query] {
        if (fn) fn(query);
      });
    };
    auto const remove = [fn = onRemove, query = query] {
      H()->defer([fn = fn, query = query] {
        if (fn) fn(query);
      });
    };
    add(std::make_shared<HistoryRow>(query, pick, remove));
  }
  UiaStructureChanged();
}

void SearchHistory::setOpen(bool open) {
  if (open == m_open) return;
  m_open = open;
  visible = true;
  a11y.exposed = open;
  m_opening.animateTo(open ? 1.0f : 0.0f, 180);
  invalidateLayout();
  UiaStructureChanged();
}

Widget* SearchHistory::hitTest(Point local) {
  if (!m_open || local.y >= bounds().h * m_opening.value()) return nullptr;
  return Stack::hitTest(local);
}

void SearchHistory::paint(Painter& p) {
  float const amount = m_opening.value();
  if (!m_open && amount <= 0) {
    visible = false;
    invalidateLayout();
    return;
  }
  Rect reveal = localBounds();
  reveal.h *= amount;
  p.pushClip(reveal);
  p.fillRound(reveal, 14, Pal().high);
  p.strokeRound(reveal, 14, 1, Pal().outlineVar);
  paintChildren(p);
  p.popClip();
}

}  // namespace cr
