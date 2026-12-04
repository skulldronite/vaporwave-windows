#pragma once
#include <cstdint>
// The widget tree. Every visible thing is a Widget: it has a size and position in device-independent pixels (DIPs, 1
// DIP = 1/96 inch, scaled by the monitor's DPI), draws itself with a Painter, receives pointer and keyboard input, and
// carries the accessibility description (name / role / state / focus) that the screen-reader bridge will expose.
#include "core/Anim.h"
#include "gfx/Gfx.h"
#include "gfx/ImageCache.h"
#include "gfx/Text.h"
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
    [[nodiscard]] bool contains(Point p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
};

// ---- accessibility description (exposed to Windows by the UI Automation bridge) ----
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
    bool exposed = true;  // false while this subtree is covered by another view; painting is unaffected
};

// ---- input ----
struct PointerEvent {
    enum class Type : std::uint8_t { Move, Down, Up, Wheel, Leave };
    using enum Type;
    Type type = Move;
    Point pos;        // in the receiving widget's own coordinates
    int button = 0;   // 1 left, 2 right, 3 middle
    float wheel = 0;  // wheel notches (positive: away from the user)
    bool shift = false, ctrl = false;
};
struct KeyEvent {
    UINT vk = 0;
    bool shift = false, ctrl = false, alt = false;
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
    virtual void setFocus(Widget* w) = 0;
    [[nodiscard]] virtual Widget* focus() const = 0;
    [[nodiscard]] virtual bool
    focusVisible() const = 0;             // keyboard focus ring wanted (focus arrived by keyboard, not by mouse)
    virtual void capture(Widget* w) = 0;  // route all pointer input to w until released (nullptr releases)
    virtual void forget(Widget* w) = 0;   // w is being destroyed
    virtual void setCursor(LPCWSTR cursor) = 0;
    [[nodiscard]] virtual float scale() const = 0;  // pixels per DIP
    [[nodiscard]] virtual bool maximized() const = 0;
    virtual void sysCommand(int sc) = 0;  // SC_MINIMIZE, SC_MAXIMIZE, SC_RESTORE, SC_CLOSE
    virtual Gfx& gfx() = 0;
    virtual TextEngine& text() = 0;
    virtual ImageCache& images() = 0;
    // popups: menus, dialogs. `at` is the top-left in window DIPs (negative x: centred). A modal popup dims the window
    // and blocks input behind it; any other popup closes when you click outside it or press Esc.
    virtual void showPopup(std::shared_ptr<Widget> w, Point at, bool modal) = 0;
    virtual void closePopups() = 0;
    virtual void closePopupsAfter(Widget* popup) = 0;  // close descendants, retaining the parent menu
    virtual void showToast(const std::wstring& text) = 0;
    // runs on the next ~30 Hz tick, outside painting and input handling
    virtual void defer(std::function<void()> fn) = 0;
    virtual Widget* topWidgetAt(Point dip) = 0;  // the widget that receives input at a window point (popups included)
    virtual void applyTheme() = 0;               // the theme settings changed: rebuild the palette and redraw
    [[nodiscard]] virtual HWND hwnd() const = 0;
    virtual void moveFocus(bool back) = 0;  // Tab / Shift+Tab
    // lets the window route the native edit box's messages
    virtual void registerEdit(HWND edit, class TextInput* t) = 0;
    virtual void unregisterEdit(HWND edit) = 0;
};
Host* H();
void SetHost(Host* h);

// ---- drawing ----
// One colour stop of a linear gradient: `position` runs from 0 (start) to 1 (end).
struct GradientStop {
    float position = 0;
    Color color;
};

class Painter {
public:
    Painter(ID2D1DeviceContext* dc, TextEngine* text) : m_dc(dc), m_text(text) {
        dc->CreateSolidColorBrush(D2D1::ColorF(0), &m_brush);
    }
    [[nodiscard]] ID2D1DeviceContext* dc() const { return m_dc; }
    TextEngine& text() { return *m_text; }

    void clear(Color c);
    void fillRect(Rect r, Color c);
    void fillRound(Rect r, float radius, Color c);
    void strokeRound(Rect r, float radius, float width, Color c);
    void fillEllipse(Point centre, float rx, float ry, Color c);
    void drawText(IDWriteTextLayout* l, Point at, Color c);
    // fills r (rounded) with a linear gradient; from / to are fractions of the rectangle (0..1)
    void gradient(Rect r, float radius, const std::vector<GradientStop>& stops, Point from, Point to);
    void maskFill(ID2D1Bitmap* mask, Rect dst,
                  Color c);  // fills dst with a colour through a bitmap's alpha (soft glows)
    void bitmap(ID2D1Bitmap* b, Rect dst, float opacity = 1.0f);
    void strokeCircle(Point centre, float radius, float width, ID2D1StrokeStyle* style, Color c,
                      float startDegrees);  // dashed circle that starts at an angle
    void strokeGeometry(ID2D1Geometry* g, ID2D1StrokeStyle* style, float scale, float tx, float ty, float width,
                        Color c);  // outline of a shape scaled and moved
    void pushClip(Rect r);
    void popClip();
    // draws `children` at their offset inside the current widget
    void save();
    void restore();
    void pushOpacity(float a);  // everything until popOpacity() is drawn at this opacity (use sparingly)
    void popOpacity();
    void translate(float x, float y);
    void rotate(float degrees, float cx, float cy);
    void scale(float sx, float sy, float cx, float cy);  // about a centre point (sx < 0 mirrors)
    void fillPolygon(const std::vector<Point>& pts, Color c);

private:
    void brush(Color c) { m_brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a)); }
    ID2D1DeviceContext* m_dc;
    TextEngine* m_text;
    ComPtr<ID2D1SolidColorBrush> m_brush;
    std::vector<D2D1_MATRIX_3X2_F> m_stack;
};

// ---- the widget ----
class Widget : public std::enable_shared_from_this<Widget> {
public:
    Widget() = default;
    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;
    Widget(Widget&&) = delete;
    Widget& operator=(Widget&&) = delete;
    virtual ~Widget();

    // tree
    void add(std::shared_ptr<Widget> child);
    void remove(Widget* child);
    void clearChildren();  // not from inside one of the children's own handlers
    Widget* parent() const { return m_parent; }
    void setParentRaw(Widget* p) {
        m_parent = p;
    }  // for containers that manage their children themselves (virtual lists)
    const std::vector<std::shared_ptr<Widget>>& children() const { return m_kids; }

    // layout: measure() says how big the widget wants to be inside `avail`; arrange() places it (rect is in the
    // parent's coordinates)
    virtual Size measure(Size avail);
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
    float maxWidth = -1;            // upper limit for the width when >= 0
    Insets margin;

    // painting: draws this widget; the default draws the children
    virtual void paint(Painter& p);
    void paintChildren(Painter& p);
    static void invalidate();        // ask for a new frame
    static void invalidateLayout();  // ask for a new layout and frame

    // input (pointer positions are in this widget's own coordinates). Return true when the event was used.
    virtual bool pointer(const PointerEvent& e) {
        (void)e;
        return false;
    }
    virtual void hover(bool on) { (void)on; }
    virtual bool key(const KeyEvent& e) {
        (void)e;
        return false;
    }
    virtual bool character(wchar_t c) {
        (void)c;
        return false;
    }
    virtual void focusChanged(bool focused) { (void)focused; }
    virtual bool invokable() const { return false; }  // can be activated by a screen reader ("click")
    virtual void invoke() {}
    // what the non-client hit test should say here (HTCLIENT by default; the caption bar answers HTCAPTION, HTCLOSE
    // ...)
    virtual int ncHit(Point local) {
        (void)local;
        return 1;
    }
    virtual Widget* hitTest(Point local);  // deepest visible widget under `local`
    Point toLocal(Point wp) const;
    Point toWindow(Point lp) const;

    A11y a11y;
    std::wstring tooltip;  // shown after the pointer rests on the widget for a moment
    bool focusable = false;
    bool visible = true;

protected:
    Rect m_bounds;
    Widget* m_parent = nullptr;
    std::vector<std::shared_ptr<Widget>> m_kids;
};

// ---- basic widgets ----
class Label : public Widget {
public:
    Label(std::wstring text, TextStyle style, bool dim = false);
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
    bool centerMain = false;     // centre the children along the stack's direction when nothing is flexible
    bool fill = false;           // draw a panel colour behind (uses the surface colour)
    void paint(Painter& p) override;
};

class Button : public Widget {
public:
    Button(std::wstring label, std::function<void()> onClick, bool filled = false);
    Size measure(Size avail) override;
    void paint(Painter& p) override;
    bool pointer(const PointerEvent& e) override;
    void hover(bool on) override;
    bool key(const KeyEvent& e) override;
    void focusChanged(bool f) override;
    void setLabel(std::wstring l);
    void setEnabled(bool on);
    void setDice(bool on) {
        m_dice = on;
        invalidateLayout();
    }  // a die on the left that rolls when clicked, then the click happens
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
    bool m_dice = false, m_rolling = false;
    double m_rollT0 = 0;
    int m_dieValue = 5;
    int m_rollStep = -1;
};

}  // namespace cr
