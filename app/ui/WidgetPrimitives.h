// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
// The widget tree. Every visible thing is a Widget: it has a size and position in
// device-independent pixels (DIPs, 1 DIP = 1/96 inch, scaled by the monitor's DPI), draws itself
// with a Painter, receives pointer and keyboard input, and carries the accessibility description
// (name / role / state / focus) that the screen-reader bridge will expose.
#include "core/Anim.h"
#include "gfx/Gfx.h"
#include "gfx/ImageCache.h"
#include "gfx/Text.h"
#include "library/PadBindings.h"
#include "ui/Theme.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cr {

struct Point {
  float x = 0, y = 0;
};
struct Size {
  float w = 0, h = 0;
};
struct Insets {
  float l = 0, t = 0, r = 0, b = 0;
  Insets() = default;
  explicit Insets(float all) : l(all), t(all), r(all), b(all) {}
  Insets(float h, float v) : l(h), t(v), r(h), b(v) {}
  Insets(float l_, float t_, float r_, float b_) : l(l_), t(t_), r(r_), b(b_) {}
};
struct Rect {
  float x = 0, y = 0, w = 0, h = 0;
  [[nodiscard]] bool contains(Point p) const {
    return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h;
  }
  [[nodiscard]] Rect inflated(float d) const {
    return Rect{.x = x - d, .y = y - d, .w = w + 2 * d, .h = h + 2 * d};
  }
};

// accessibility description (exposed to Windows by the UI Automation bridge)
enum class Role : std::uint8_t {
  None,
  Window,
  Pane,
  Text,
  Button,
  Image,
  List,
  ListItem,
  Slider,
  Edit,
  Menu,
  MenuItem,
  Tab,
  TabItem,
  CheckBox,
  ScrollBar,
  ToolTip
};
struct A11y {
  std::wstring name;  // what a screen reader announces
  std::wstring description;
  Role role = Role::None;
  bool enabled = true;
  bool exposed =
      true;  // false while this subtree is covered by another view; painting is unaffected
};

// input
struct PointerEvent {
  enum class Type : std::uint8_t { Move, Down, Up, Wheel, Leave };
  using enum Type;
  Type type = Move;
  Point pos;        // in the receiving widget's own coordinates
  int button = 0;   // 1 left, 2 right, 3 middle
  float wheel = 0;  // wheel notches (positive: away from the user)
  bool shift = false, ctrl = false;
  bool touch = false;
};
struct KeyEvent {
  UINT vk = 0;
  bool shift = false, ctrl = false, alt = false;
  bool repeat = false;  // a held key's repeated WM_KEYDOWN, not its initial press
};

class Widget;

// What a widget may ask of the window it lives in.
struct Host {
  Host() = default;
  Host(const Host&) = delete;
  Host& operator=(const Host&) = delete;
  Host(Host&&) = delete;
  Host& operator=(Host&&) = delete;
  virtual ~Host() = default;
  virtual void requestFrame() = 0;   // something visible changed: draw a frame
  virtual void requestLayout() = 0;  // sizes may have changed: lay out again, then draw
  // draw one more frame about `ms` from now (an animation that needs less than the display rate)
  virtual void requestFrameAfter(double ms) = 0;
  virtual void setFocus(Widget* w) = 0;
  [[nodiscard]] virtual Widget* focus() const = 0;
  [[nodiscard]] virtual bool focusVisible()
      const = 0;  // keyboard focus ring wanted (focus arrived by keyboard, not by mouse)
  virtual void capture(
      Widget* w) = 0;  // route all pointer input to w until released (nullptr releases)
  virtual void forget(Widget* w) = 0;  // w is being destroyed
  virtual void setCursor(LPCWSTR cursor) = 0;
  [[nodiscard]] virtual float scale() const = 0;  // pixels per DIP
  [[nodiscard]] virtual bool maximized() const = 0;
  virtual void sysCommand(int sc) = 0;  // SC_MINIMIZE, SC_MAXIMIZE, SC_RESTORE, SC_CLOSE
  virtual Gfx& gfx() = 0;
  virtual TextEngine& text() = 0;
  virtual ImageCache& images() = 0;
  // popups: menus, dialogs. `at` is the top-left in window DIPs (negative x: centred). A modal
  // popup dims the window and blocks input behind it; any other popup closes when you click outside
  // it or press Esc.
  virtual void showPopup(std::shared_ptr<Widget> w, Point at, bool modal) = 0;
  virtual void closePopups() = 0;
  virtual void closePopupsAfter(Widget* popup) = 0;  // close descendants, retaining the parent menu
  virtual void showToast(const std::wstring& toastText) = 0;
  // runs on the next ~30 Hz tick, outside painting and input handling
  virtual void defer(std::function<void()> fn) = 0;
  virtual Widget* topWidgetAt(
      Point dip) = 0;  // the widget that receives input at a window point (popups included)
  virtual void applyTheme() = 0;  // the theme settings changed: rebuild the palette and redraw
  [[nodiscard]] virtual HWND hwnd() const = 0;
  virtual void moveFocus(bool back) = 0;  // Tab / Shift+Tab
  // lets the window route the native edit box's messages
  virtual void registerEdit(HWND edit, class TextInput* t) = 0;
  virtual void unregisterEdit(HWND edit) = 0;
  // controller: whether a pad is connected, and which button runs each command
  [[nodiscard]] virtual bool controllerConnected() const { return false; }
  virtual void setPadBindings(const vw::PadBindings& bindings) { (void)bindings; }
  [[nodiscard]] virtual vw::PadBindings padBindings() const { return vw::DefaultPadBindings(); }
  // The next controller button press is reported to `capture` instead of running its command (the
  // rebinding dialog). Pass an empty function to stop listening.
  virtual void capturePadButton(std::function<void(vw::PadButton)> capture) { (void)capture; }
};
Host* H();
void SetHost(Host* h);
// The mouse pointer in window DIPs as the widgets see it (mirrored back in a right-to-left
// language, where the window is drawn mirrored).
Point CursorInWindow();

// drawing
// One colour stop of a linear gradient: `position` runs from 0 (start) to 1 (end).
struct GradientStop {
  float position = 0;
  Color color;
};

class Painter {
 public:
  // The device context outlives the frame, so a Painter always starts from a plain transform.
  Painter(ID2D1DeviceContext* dc, TextEngine* text) : m_dc(dc), m_text(text) {
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    dc->CreateSolidColorBrush(D2D1::ColorF(0), &m_brush);
  }
  [[nodiscard]] ID2D1DeviceContext* dc() const { return m_dc; }
  TextEngine& text() { return *m_text; }

  void clear(Color c);
  // Everything drawn from now on is mirrored left to right across a window `width` DIPs wide (a
  // right-to-left language). Text and pictures are turned back, so only their place is mirrored.
  // The flip replaces the transform (it is not stacked on it), so calling it twice changes nothing.
  void mirrorAcross(float width);
  [[nodiscard]] bool mirrored() const { return m_mirrored; }
  // Between these two, `box` is drawn as in a left-to-right window: its place is still mirrored,
  // its content is not (a text field that is handed finished left-to-right pixels).
  void beginUnmirrored(Rect box);
  void endUnmirrored();
  void fillRect(Rect r, Color c);
  // makes r fully transparent, so the layers behind the window's drawing show through
  void punch(Rect r);
  void fillRound(Rect r, float rad, Color c);
  void strokeRound(Rect r, float rad, float width, Color c, ID2D1StrokeStyle* style = nullptr);
  void fillEllipse(Point centre, float rx, float ry, Color c);
  // `followsWindow`: in a mirrored window the glyphs are mirrored too (an arrow), not turned back
  void drawText(IDWriteTextLayout* l, Point at, Color c, bool followsWindow = false);
  // fills r (rounded) with a linear gradient; from / to are fractions of the rectangle (0..1)
  void gradient(Rect r, float radius, const std::vector<GradientStop>& stops, Point from, Point to);
  void bitmap(ID2D1Bitmap* b, Rect dst, float opacity = 1.0f);
  void strokeCircle(Point centre, float radius, float width, ID2D1StrokeStyle* style, Color c,
                    float startDegrees);  // dashed circle that starts at an angle
  void strokeGeometry(ID2D1Geometry* g, ID2D1StrokeStyle* style, float geometryScale, float tx,
                      float ty, float width,
                      Color c);  // outline of a shape scaled and moved
  void pushClip(Rect r);
  void popClip();
  // draws `children` at their offset inside the current widget
  void save();
  void restore();
  // Everything until popOpacity() is drawn at this opacity (use sparingly). `bounds` (in the
  // current coordinates) must contain all of that content: it sizes the offscreen layer, so a
  // tight rectangle is much cheaper than a window-sized one.
  void pushOpacity(float a, Rect bounds);
  void popOpacity();
  void translate(float x, float y);
  void rotate(float deg, float cx, float cy);
  void scale(float sx, float sy, float cx, float cy);  // about a centre point (sx < 0 mirrors)
  void fillPolygon(const std::vector<Point>& pts, Color c);
  void fillGeometry(ID2D1Geometry* g, Color c);  // a prebuilt shape (see ui/PathGeometry.h)

 private:
  void brush(Color c) { m_brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a)); }
  ID2D1DeviceContext* m_dc;
  TextEngine* m_text;
  ComPtr<ID2D1SolidColorBrush> m_brush;
  std::vector<D2D1_MATRIX_3X2_F> m_stack;
  bool m_mirrored = false;
  std::vector<bool> m_mirrorStack;  // m_mirrored before each beginUnmirrored
};

}  // namespace cr
