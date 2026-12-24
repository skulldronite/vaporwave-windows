// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The application window: a Win32 window with our own title bar, the graphics device, the widget
// tree, input routing, focus, DPI, and the frame loop. The loop only draws while something is
// animating or changed; otherwise the thread sleeps (0 % CPU).
#include "gfx/Gfx.h"
#include "gfx/Text.h"
#include "ui/Automation.h"
#include "ui/Caption.h"
#include "ui/InputNavigation.h"
#include "ui/ThemeFade.h"
#include "ui/Widget.h"
#include "util/I18n.h"

#include <oleidl.h>
#include <wrl/client.h>

#include <algorithm>
#include <functional>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

namespace cr {

struct WindowOptions {
  std::wstring title = L"Vaporwave";
  int width = 1280, height = 800;  // in DIPs
  int theme = 0;                   // 0 system, 1 light, 2 dark
  int page = 0;                    // 0 basics, 1 grid, 2 list
  bool noLeave =
      false;  // tests only: posted mouse messages must not be followed by a 'pointer left'
  bool topmost =
      false;          // tests only: keep the window above others so a screen capture sees only it
  bool warp = false;  // force the software renderer (tests the fallback used when there is no GPU)
  bool hidden = false;   // owned component-test window; never affects normal app startup
  bool gallery = false;  // the phase-1 widget gallery instead of the app
  bool hud = false;      // frame counter in the corner
  double autotestSeconds =
      0;                  // > 0: run the gallery's moving bar that long, log its time span, quit
  bool idletest = false;  // measure the CPU used by an idle open window, log it, quit
  std::wstring out = L"cr_result.txt";
};

class Window : public Host, public UiaHost {
 public:
  Window() = default;
  ~Window() override;
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;
  Window(Window&&) = delete;
  Window& operator=(Window&&) = delete;

  bool create(HINSTANCE inst, const WindowOptions& opt);
  int run();
  void setRoot(std::shared_ptr<Widget> root);
  // Shared native input entry points, also exercised by deterministic component tests.
  void touchEvent(PointerEvent::Type type, Point pixels, bool cancelled = false);
  void padAction(PadAction action);
  bool padButton(vw::PadButton button);  // offers a button to the top dialog
  std::function<void(PadAction)> onPadCommand;
  std::function<void(float)> onPadVolume;  // a trigger or button held: change in volume (+/-)
  std::function<bool(UINT msg, WPARAM w, LPARAM l, LRESULT& result)>
      onMessage;  // first look at every window message (platform integration)
  std::function<void(double dt)>
      onTick;  // about 30 times a second, from a timer (the controller and the visible state)
  std::function<bool(const KeyEvent&)> onKey;  // keys the focused widget did not use (shortcuts)
  double tickInterval = 33;                    // ms
  // Accepts files dragged onto the window (OLE drag and drop; the thread must have called
  // OleInitialize). The handler receives the dropped paths on the UI thread. Returns false when the
  // window cannot accept drops.
  bool setFileDropHandler(std::function<void(const std::vector<std::wstring>& paths)> handler);

  // Host
  void requestFrame() override { m_dirty = true; }
  void requestLayout() override {
    m_dirty = true;
    m_layoutDirty = true;
  }
  void requestFrameAfter(double ms) override {
    double const at = NowMs() + ms;
    if (m_wakeAt <= 0 || at < m_wakeAt) m_wakeAt = at;
  }
  void setFocus(Widget* w) override;
  [[nodiscard]] Widget* focus() const override { return m_focus; }
  [[nodiscard]] bool focusVisible() const override { return m_kbFocus; }
  void capture(Widget* w) override;
  void forget(Widget* w) override;
  void setCursor(LPCWSTR c) override { m_cursor = c; }
  [[nodiscard]] float scale() const override { return m_dpi / 96.0f; }
  [[nodiscard]] bool maximized() const override {
    return (m_hwnd != nullptr) && (IsZoomed(m_hwnd) != 0);
  }
  void sysCommand(int sc) override {
    PostMessageW(m_hwnd, WM_SYSCOMMAND, static_cast<WPARAM>(sc), 0);
  }
  Gfx& gfx() override { return m_gfx; }
  // UiaHost
  [[nodiscard]] HWND uiaHwnd() const override { return m_hwnd; }
  [[nodiscard]] Widget* uiaRoot() const override { return m_root.get(); }
  [[nodiscard]] std::vector<Widget*> uiaPopups() const override {
    std::vector<Widget*> v;
    v.reserve(m_popups.size());
    std::ranges::transform(m_popups, std::back_inserter(v),
                           [](const auto& popup) { return popup->w.get(); });
    return v;
  }
  [[nodiscard]] float uiaScale() const override { return m_dpi / 96.0f; }
  [[nodiscard]] Widget* uiaFocus() const override { return m_focus; }
  TextEngine& text() override { return m_text; }
  ImageCache& images() override { return m_images; }
  void showPopup(std::shared_ptr<Widget> w, Point at, bool modal) override;
  void closePopups() override;
  void closePopupsAfter(Widget* popup) override;
  void showToast(const std::wstring& toastText) override;
  void applyTheme() override;
  Widget* topWidgetAt(Point dip) override {
    if (!m_popups.empty()) {
      for (size_t i = m_popups.size(); i-- > 0;) {
        Rect const b = m_popups[i]->w->bounds();
        if (b.contains(dip))
          return m_popups[i]->w->hitTest(Point{.x = dip.x - b.x, .y = dip.y - b.y});
        if (m_popups[i]->modal) return nullptr;
      }
      return nullptr;
    }
    return m_root ? m_root->hitTest(dip) : nullptr;
  }
  void defer(std::function<void()> fn) override {
    m_deferred.push_back(std::move(fn));
    requestFrame();
  }
  [[nodiscard]] HWND hwnd() const override { return m_hwnd; }
  void moveFocus(bool back) override {
    m_kbFocus = true;
    focusNext(back);
  }
  void registerEdit(HWND e, TextInput* t) override { m_edits[e] = t; }
  void unregisterEdit(HWND e) override { m_edits.erase(e); }
  [[nodiscard]] bool controllerConnected() const override { return m_padIndex >= 0; }
  void setPadBindings(const vw::PadBindings& bindings) override { m_padBindings = bindings; }
  void capturePadButton(const std::function<void(vw::PadButton)>& handler) override {
    m_padCapture = handler;
  }

 private:
  static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l);
  LRESULT handle(HWND h, UINT m, WPARAM w, LPARAM l);
  void buildUi();
  void layout();
  // Win32/D3D dimensions are physical pixels; widget geometry uses floating-point DIPs.
  [[nodiscard]] Size clientSize() const {
    RECT pixels{};
    GetClientRect(m_hwnd, &pixels);
    return Size{.w = static_cast<float>(pixels.right - pixels.left) / scale(),
                .h = static_cast<float>(pixels.bottom - pixels.top) / scale()};
  }
  [[nodiscard]] Point toDip(POINT pixel) const {
    Point const logical = fromClient(pixel.x, pixel.y);
    return Point{.x = logical.x / scale(), .y = logical.y / scale()};
  }
  // A client pixel as the widgets see it: in a right-to-left language the whole window is drawn
  // mirrored, so the pointer is mirrored back before it is matched with the widgets.
  [[nodiscard]] Point fromClient(long x, long y) const {
    auto mirrored = static_cast<float>(x);
    if (vw::CurrentLanguage().rtl) {
      RECT pixels{};
      GetClientRect(m_hwnd, &pixels);
      mirrored = static_cast<float>(pixels.right - pixels.left - x);
    }
    return Point{.x = mirrored, .y = static_cast<float>(y)};
  }
  void render();
  void onSize();
  void pump(bool& quit);
  void setHover(Widget* w);
  void pointerEvent(PointerEvent::Type t, Point px, int button, float wheel = 0,
                    bool touch = false);
  void pollController();
  void tickTouch(double now);
  void cancelTouch();
  void focusDirection(int dx, int dy);
  [[nodiscard]] Widget* navRoot() const;  // where focus may move: a popup, the player, or the page
  void padStickScroll(short value);
  void padDirection(PadAction action);
  void padAccept();
  bool inputKey(KeyEvent event);
  Widget* touchTarget(Point dip);
  void drawControllerFocus(Painter& painter);
  void focusNext(bool back);
  int hitCode(POINT c);
  void finishAutotest();
  void onTimer(WPARAM w);

  HWND m_hwnd = nullptr;
  WindowOptions m_opt;
  Gfx m_gfx;
  TextEngine m_text;
  ImageCache m_images;
  std::shared_ptr<Widget> m_root;
  std::vector<std::function<void()>> m_deferred;
  // the hovered widget and its ancestors (like CSS :hover): a row stays lit while the pointer is
  // over its labels
  std::vector<Widget*> m_hoverChain;
  Widget *m_hover = nullptr, *m_capture = nullptr, *m_focus = nullptr;
  int m_backdropRelease = 0;
  CaptionButton* m_ncPressed = nullptr;
  LPCWSTR m_cursor = IDC_ARROW;
  float m_dpi = 96;
  bool m_systemDark = false;  // the system light / dark choice when the palette was last built
  bool m_kbFocus = false;
  bool m_controllerFocus = false;
  struct TouchState {
    bool active = false, direct = false, scrolling = false, longPress = false, bar = false;
    bool mouseIgnored = false;  // logged once for each touch
    Point start{}, last{}, routed{};
    double started = 0, lastTime = 0;
    float velocity = 0;
    UINT32 id = 0;
    std::weak_ptr<Widget> target, scroll;
  } m_touch;
  std::weak_ptr<Widget> m_inertiaScroll;
  float m_touchVelocity = 0;
  double m_inertiaTime = 0, m_padScanAt = 0;
  int m_padIndex = -1;
  bool m_padReady = false;
  InputRepeat m_padRepeat;
  vw::PadBindings m_padBindings = vw::DefaultPadBindings();
  std::function<void(vw::PadButton)> m_padCapture;
  double m_gpuWaitSince = 0;  // when the frame loop began waiting for the GPU (0: not waiting)
  bool m_dirty = true, m_layoutDirty = true, m_animating = false, m_inSizeLoop = false,
       m_trackingNc = false, m_trackingClient = false;
  uint32_t m_gfxGen = 0;
  int m_exitCode = 0;                // the value the message loop was told to quit with
  double m_wakeAt = 0;               // when a paced animation wants its next frame (NowMs); 0: none
  std::vector<double> m_frameTimes;  // for the HUD
  std::shared_ptr<class BenchBar> m_bench;
  std::vector<std::shared_ptr<Widget>> m_pages;
  std::vector<std::shared_ptr<Button>> m_tabs;
  int m_page = 0;
  void showPage(int i);
  struct Popup {
    std::shared_ptr<Widget> w;
    bool modal = false;
    uint64_t order = 0;
    Widget* prevFocus = nullptr;
    AnimatedFloat appear{0};
    AnimatedFloat presence{1};
  };
  uint64_t m_popupOrder = 0;
  std::vector<std::shared_ptr<Popup>> m_popups, m_dead,
      m_closing;  // m_closing: fading out, no longer taking input
  std::unordered_map<HWND, class TextInput*> m_edits;
  Microsoft::WRL::ComPtr<IDropTarget>
      m_dropTarget;              // registered with RegisterDragDrop, revoked in WM_DESTROY
  std::shared_ptr<Popup> m_tip;  // the tooltip, drawn above everything and never hit-tested
  Point m_lastPointer;           // window DIPs
  Point m_touchPixels;           // where a finger was last seen
  bool m_touchPointer = false;   // the latest pointer input was touch, not a mouse
  std::wstring m_toastText;
  double m_toastUntil = 0;
  AnimatedFloat m_toast{0};
  ThemeFade m_themeFade;  // light <-> dark cross-fade
  void hideTip();
  void showTip();
  static Widget* tipSource(Widget* w);
  double m_autotestT0 = 0;
  double m_lastTick = 0;
  double m_cpu0Ms = 0, m_wallStart = 0;
  friend class BenchBar;
};

}  // namespace cr
