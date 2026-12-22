// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
// Controls built on the widget kit: slider (seek bar, volume), switch, context menu, dialog.
#include "ui/AccentRoles.h"
#include "ui/Widget.h"

#include <functional>
#include <vector>

namespace cr {

// a round icon button (transport buttons, heart, queue ...): the icon comes from the icon font (or
// a system icon font)
class IconButton : public Widget {
 public:
  IconButton(std::wstring glyph, float iconSize, float box, std::function<void()> click,
             bool filled = false, const wchar_t* family = L"Vaporwave Icons");
  void setEnabled(bool on);
  void setGlyph(std::wstring g) {
    if (g != m_glyph) {
      m_glyph = std::move(g);
      invalidate();
    }
  }
  void setActive(bool on) {
    if (on != m_active) {
      m_active = on;
      if (m_animateActive) m_activeAmount.animateTo(on ? 1.0f : 0.0f, 160);
      invalidate();
    }
  }  // tinted with the accent colour
  // an active button also gets a soft circle (the EQ presets); the others only colour the icon
  void setActiveCircle(bool on) { m_activeCircle = on; }
  // a round chip behind the icon, always: grey when off, the cover's colour when on
  void setChip() { m_chip = true; }
  void setPlain() { m_plain = true; }        // icon only, including on hover
  // an arrow: in a right-to-left language the window is mirrored and the arrow with it
  void setPointsWithWindow() { m_followsWindow = true; }
  void setNoShrink() { m_noShrink = true; }
  void setStablePress() { m_stablePress = true; setNoShrink(); }
  void animateActiveColor() {
    m_animateActive = true;
    m_activeAmount.set(m_active ? 1.0f : 0.0f);
  }
  // one-shot effects on the icon (the same ones the WinUI version has)
  enum class Fx : std::uint8_t { Bump, Flip, Pop };
  void play(Fx fx);
  void setHeartState(bool enabled, bool animate);
  void setShuffleState(bool enabled, bool animate);
  void setRepeatState(int mode, bool animate);
  void bumpOnClick() {
    m_clickFx = 1;
  }  // the bump on every click (next / previous / tempo presets)
  void enableMorph(bool playing);  // the icon is the play <-> pause shape-morph instead of a glyph
  void setPlaying(bool playing, bool animate = true);
  void setTintRoles(const AccentRoles& roles) {
    auto different = [](Color a, Color b) {
      return a.r != b.r || a.g != b.g || a.b != b.b || a.a != b.a;
    };
    if (!m_hasRoleTint || different(roles.fill, m_roleTint.fill) ||
        different(roles.ink, m_roleTint.ink) || different(roles.onFill, m_roleTint.onFill)) {
      m_roleTint = roles;
      m_hasRoleTint = true;
      invalidate();
    }
  }
  void setTint(Color c) {
    bool const wasRoles = m_hasRoleTint;
    m_hasRoleTint = false;
    if (wasRoles || c.r != m_tint.r || c.g != m_tint.g || c.b != m_tint.b) {
      m_tint = c;
      invalidate();
    }
  }  // accent colour instead of the theme's (Now Playing's cover colour)
  void setPresence(float v) {
    if (v != m_presence) {
      m_presence = v;
      invalidate();
    }
  }  // 0..1: the icon shrinks and fades (a button collapsing in / out)
  void spinOnClick(float direction) {
    m_spinDir = direction;
  }  // the icon makes one more full turn on every click
  void setBadge(std::wstring b) {
    if (b != m_badge) {
      m_badge = std::move(b);
      invalidate();
    }
  }  // a small digit on the icon (repeat one)
  Size measure(Size) override { return Size{.w = m_box, .h = m_box}; }
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool f) override;
  bool invokable() const override { return true; }
  void invoke() override { fire(); }
  // nothing about the button is changing or highlighted: it looks the same on every frame
  [[nodiscard]] bool atRest() const {
    return !m_kbFocus && !m_down && !m_hover.moving() && m_hover.value() == 0.0f &&
           !m_press.moving() && m_press.value() == 0.0f && !m_scale.moving() && !m_fx.moving() &&
           !m_spin.moving() && !m_morph.moving() && !m_transportT.moving() &&
           !m_heartFill.moving() && !m_heartPulse.moving() && !m_activeAmount.moving();
  }
  std::function<void()> onClick;

 protected:
  void paintMorph(Painter& painter, Rect rect, Color ink);
  virtual void paintGlyph(Painter& painter, Rect rect, Color ink);

 private:
  void paintHeart(Painter& p, Rect r, Color ink);
  void paintTransport(Painter& p, Rect r, Color ink);
  void fire() {
    if (!a11y.enabled) return;
    if (m_clickFx == 1) play(Fx::Bump);
    if (m_spinDir != 0) {
      m_spinTarget += 360.0f * m_spinDir;
      m_spin.animateTo(m_spinTarget, 500);
    }
    if (onClick) onClick();
  }
  std::wstring m_glyph, m_badge;
  const wchar_t* m_family;
  float m_icon, m_box;
  bool m_filled, m_active = false, m_activeCircle = false, m_noShrink = false;
  bool m_chip = false, m_down = false, m_kbFocus = false, m_plain = false;
  bool m_followsWindow = false;
  bool m_animateActive = false, m_stablePress = false;
  AnimatedFloat m_activeAmount{0};
  AnimatedFloat m_hover{0}, m_press{0}, m_spin{0}, m_scale{1}, m_fx{1}, m_morph{1};
  float m_presence = 1;
  bool m_hasRoleTint = false;
  AccentRoles m_roleTint{};
  Color m_tint{.r = -1, .g = 0, .b = 0, .a = 1};
  int m_fxKind = 0, m_clickFx = 0;
  bool m_morphOn = false;
  ComPtr<ID2D1PathGeometry> m_morphShape;  // the morph icon's outline, rebuilt only when it changes
  float m_morphKey[4] = {-1, -1, -1, -1};  // morph value, x, y, scale the outline was built for
  float m_spinDir = 0, m_spinTarget = 0;
  int m_transport = 0, m_repeatMode = 0, m_previousRepeat = 0;
  AnimatedFloat m_transportT{1};
  bool m_heartOn = false;
  AnimatedFloat m_heartFill{0}, m_heartPulse{1};
  ComPtr<ID2D1PathGeometry> m_heartShape;
};

// a horizontal slider with a value from 0 to 1 (the seek bar and the volume bar are this)
class Slider : public Widget {
 public:
  Slider();
  bool directTouch() const override { return true; }
  void setEnabled(bool on);
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool f) override;
  void setValue(float v);  // from code (does not call onChange)
  void animateValue(float v, float milliseconds = 200);
  float value() const { return m_value; }
  float displayedValue() const;
  void cancelClickAnimation();
  // Would setting `v` move the bar by at least one device pixel (or reach either end)? A progress
  // bar that polls the player uses this to skip redraws nobody could see.
  [[nodiscard]] bool movesVisibly(float v) const;
  bool dragging() const { return m_drag; }
  bool pointerSliding() const { return m_drag && m_pointerMoved; }
  std::function<void(float value, bool final)> onChange;  // final == false while dragging
  bool animateSteps = false;  // stepped audio controls animate drag and keyboard targets
  bool animateClicks = false;  // playback sliders only; dragging stays direct
  bool alwaysShowThumb = false;
  bool vertical = false;                        // value 0 at the bottom, 1 at the top
  float step = 0.05f;                           // keyboard step
  Color fill{.r = -1, .g = 0, .b = 0, .a = 1};  // r < 0: use the primary colour

 private:
  void setFromX(float x, bool final);
  void updateThumb();
  float len() const { return vertical ? m_bounds.h : m_bounds.w; }
  float axis(Point p) const { return vertical ? m_bounds.h - p.y : p.x; }
  float m_value = 0;
  bool m_drag = false, m_kbFocus = false, m_over = false, m_pointerMoved = false;
  float m_pressAxis = 0;
  AnimatedFloat m_hover{0}, m_thumb{0}, m_display{0}, m_clickOffset{0};
};

class Switch : public Widget {
 public:
  explicit Switch(bool on = false);
  Size measure(Size) override { return Size{.w = 44, .h = 24}; }
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool f) override;
  void hover(bool on) override;
  void set(bool on, bool animate = true);
  bool isOn() const { return m_on; }
  std::function<void(bool)> onChange;

 private:
  void toggle();
  bool m_on = false, m_kbFocus = false;
  AnimatedFloat m_t{0}, m_hover{0};
};

struct MenuItem {
  std::wstring label;
  std::wstring glyph;     // optional icon (icon font)
  std::wstring shortcut;  // right-aligned hint
  std::function<void()> onClick;
  bool separator = false;
  bool enabled = true;
  bool checked = false;
  bool systemIcon =
      false;  // the glyph is from Segoe Fluent Icons / MDL2 instead of the app's own icon font
  std::vector<MenuItem> children;  // nonempty: opens an adjacent submenu
};

// shows a context menu with its top-left at `at` (window DIPs); it closes when an item is chosen or
// you click elsewhere
struct MenuOptions {
  bool compact = false;     // label-only rows without an icon gutter
  bool mirrored = false;    // trailing labels, leading checkmarks
  bool alignRight = false;  // anchor the popup by its right edge
  std::function<void()> onClose;
};
void ShowMenu(const std::vector<MenuItem>& items, Point at, MenuOptions options = {});

struct DialogButton {
  std::wstring label;
  bool primary = false;
  std::function<void()> onClick;  // the dialog closes first
};
void ShowDialog(const std::wstring& title, const std::wstring& message,
                const std::vector<DialogButton>& buttons);
// asks for a line of text (a playlist name); onOk gets the text when it is not empty
void ShowTextDialog(const std::wstring& title, const std::wstring& placeholder,
                    const std::wstring& initial, const std::wstring& okLabel,
                    std::function<void(const std::wstring&)> onOk);

}  // namespace cr
