// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/CardShuffle.h"
#include "ui/WidgetPrimitives.h"

namespace cr {
// the widget
class Widget : public std::enable_shared_from_this<Widget> {
 public:
  Widget() = default;
  Widget(const Widget&) = delete;
  Widget& operator=(const Widget&) = delete;
  Widget(Widget&&) = delete;
  Widget& operator=(Widget&&) = delete;
  virtual ~Widget();

  // tree
  void add(std::shared_ptr<Widget> c);
  void remove(Widget* c);
  void clearChildren();  // not from inside one of the children's own handlers
  Widget* parent() const { return m_parent; }
  void setParentRaw(Widget* p) {
    m_parent = p;
  }  // for containers that manage their children themselves (virtual lists)
  const std::vector<std::shared_ptr<Widget>>& children() const { return m_kids; }

  // layout: measure() says how big the widget wants to be inside `avail`; arrange() places it (rect
  // is in the parent's coordinates)
  virtual Size measure(Size avail);
  virtual float layoutPresence() const { return 1.0f; }
  virtual void arrange(Rect r);
  Rect bounds() const { return m_bounds; }  // in the parent's coordinates
  void setPosition(float x, float y) {
    m_bounds.x = x;
    m_bounds.y = y;
  }  // moves without a layout pass (scrolling)
  Rect localBounds() const { return Rect{.x = 0, .y = 0, .w = m_bounds.w, .h = m_bounds.h}; }
  Size desired(Size avail);  // measure() with the fixed width / height applied

  // size hints used by containers
  float width = -1, height = -1;  // fixed size when >= 0
  float flex = 0;                 // share of the leftover space in a stack
  bool dismissOnBackdrop = false;
  bool suspendWhenCovered = false;
  bool shareModalBackdrop = false;  // nested extensions retain the existing dimming layer
  bool dimPreviousPopup = false;    // dim only the parent card for a nested confirmation
  float maxWidth = -1;              // upper limit for the width when >= 0
  Insets margin;

  // painting: draws this widget; the default draws the children
  virtual void paint(Painter& p);
  void paintChildren(Painter& p) const;
  static void invalidate();        // ask for a new frame
  static void invalidateLayout();  // ask for a new layout and frame

  // input (pointer positions are in this widget's own coordinates). Return true when the event was
  // used.
  virtual bool pointer(const PointerEvent& e) {
    (void)e;
    return false;
  }
  virtual void hover(bool on) { (void)on; }
  // Drop hover and press looks at once, without fading: a recycled row is about to show another
  // item.
  virtual void resetInteraction() {}
  // Windows took the pointer away: end a drag, since its release will never arrive.
  virtual void captureLost() {}
  // A controller button, offered to the top dialog before its configured job. True: used up.
  virtual bool padButton(vw::PadButton button) {
    (void)button;
    return false;
  }
  virtual bool padRepeats(vw::PadButton button) const {  // held down, does it fire again?
    (void)button;
    return false;
  }
  virtual bool key(const KeyEvent& e) {
    (void)e;
    return false;
  }
  virtual bool captureKey(const KeyEvent& e) {
    (void)e;
    return false;
  }
  virtual bool character(wchar_t c) {
    (void)c;
    return false;
  }
  virtual void focusChanged(bool focused) { (void)focused; }
  virtual void popupClosed() {}                     // notified when a popup begins closing
  virtual bool invokable() const { return false; }  // can be activated by a screen reader ("click")
  // Sliders, trim handles and queue grips own touch drags instead of scrolling their parent.
  virtual bool directTouch() const { return false; }
  virtual void invoke() {}
  // what the non-client hit test should say here (HTCLIENT by default; the caption bar answers
  // HTCAPTION, HTCLOSE
  // ...)
  virtual int ncHit(Point local) {
    (void)local;
    return 1;
  }
  virtual Widget* hitTest(Point local);  // deepest visible widget under `local`
  Point toLocal(Point wp) const;
  Point toWindow(Point lp) const;
  virtual Rect tooltipAnchor() const {
    Point const at = toWindow({});
    return Rect{.x = at.x, .y = at.y, .w = m_bounds.w, .h = m_bounds.h};
  }

  A11y a11y;
  std::wstring tooltip;  // shown after the pointer rests on the widget for a moment
  bool focusable = false;
  std::weak_ptr<Widget> navLeft, navRight;  // where Left / Right go, if not by position
  // While visible, controller and keyboard focus movement stays inside this widget (the full-screen
  // player), the way it does for a popup, so focus can never wander to what the widget covers.
  bool focusTrap = false;
  bool visible = true;
  // Fully covered by something opaque drawn on top of it: the parent skips painting it (it still
  // takes part in layout, input and accessibility).
  bool occluded = false;
  // Native child surfaces wait until a composited popup transition has finished.
  bool nativeContentVisible = true;

 protected:
  Rect m_bounds;
  Widget* m_parent = nullptr;
  std::vector<std::shared_ptr<Widget>> m_kids;
};

// basic widgets
class Label : public Widget {
 public:
  Label(std::wstring text, TextStyle st, bool dim_ = false);
  void setText(std::wstring t);          // text changed: size may change, lay out again
  void setTextNoLayout(std::wstring t);  // same size slot (virtualised items): only redraw
  const std::wstring& text() const { return m_text; }
  void setColor(Color c) {
    m_color = c;
    m_custom = true;
    invalidate();
  }
  void resetColor() {
    m_custom = false;
    invalidate();
  }
  Size measure(Size avail) override;
  void paint(Painter& p) override;
  TextStyle style;
  bool dim;
  bool accent = false;  // drawn in the theme's accent colour (follows theme changes)

 private:
  std::wstring m_text;
  Color m_color;
  bool m_custom = false;
};

class Spacer : public Widget {
 public:
  explicit Spacer(float w = 0, float h = 0, float flex_ = 0) {
    width = w;
    height = h;
    flex = flex_;
  }
};

enum class Align : std::uint8_t { Start, Center, End, Stretch };

// lays children out in a row or a column
class Stack : public Widget {
 public:
  explicit Stack(bool vertical) : vertical(vertical) {}
  Size measure(Size avail) override;
  void arrange(Rect r) override;
  bool vertical;
  float spacing = 0;
  Insets padding;
  Align cross = Align::Start;  // alignment across the stack's direction
  bool centerMain =
      false;          // centre the children along the stack's direction when nothing is flexible
  bool fill = false;  // draw a panel colour behind (uses the surface colour)
  void paint(Painter& p) override;
};

class Button : public Widget {
 public:
  Button(std::wstring label, std::function<void()> click, bool filled_ = false);
  Size measure(Size) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool f) override;
  void setLabel(std::wstring l);
  const std::wstring& label() const { return m_label; }
  void setEnabled(bool on);
  void setCardShuffle(bool on) {
    m_shuffle = on;
    invalidateLayout();
  }  // a deck on the left that shuffles before invoking the click
  void setFilled(bool f) {
    if (f != filled) {
      filled = f;
      invalidate();
    }
  }
  bool invokable() const override { return true; }
  void invoke() override { fire(); }
  std::function<void()> onClick;
  bool filled;
  TextStyle style;

 private:
  void fire();
  std::wstring m_label;
  AnimatedFloat m_hover{0}, m_press{0}, m_focus{0};
  bool m_down = false, m_isHover = false, m_kbFocus = false;
  bool m_shuffle = false, m_shuffling = false;
  double m_shuffleT0 = 0;
  CardSuit m_cardSuit = CardSuit::Diamond;
  CardSuit m_nextCardSuit = CardSuit::Diamond;
};

}  // namespace cr
