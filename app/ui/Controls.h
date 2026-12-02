#pragma once
#include <cstdint>
// Controls built on the widget kit: slider (seek bar, volume), switch, context menu, dialog.
#include "ui/Widget.h"

#include <functional>
#include <vector>

namespace cr {

// a round icon button (transport buttons, heart, queue ...): the icon comes from the icon font (or a system icon font)
class IconButton : public Widget {
public:
    IconButton(std::wstring glyph, float iconSize, float box, std::function<void()> onClick, bool filled = false,
               const wchar_t* family = L"Vaporwave Icons");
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
            invalidate();
        }
    }  // tinted with the accent colour
    // one-shot effects on the icon (the same ones the WinUI version has)
    enum class Fx : std::uint8_t { Bump, Flip, Pop };
    void play(Fx fx);
    void bumpOnClick() { m_clickFx = 1; }  // the bump on every click (next / previous / tempo presets)
    void enableMorph(bool playing);        // the icon is the play <-> pause shape-morph instead of a glyph
    void setPlaying(bool playing, bool animate = true);
    void setTint(Color c) {
        if (c.r != m_tint.r || c.g != m_tint.g || c.b != m_tint.b) {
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
    void spinOnClick(float direction) { m_spinDir = direction; }  // the icon makes one more full turn on every click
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
    std::function<void()> onClick;

protected:
    virtual void paintGlyph(Painter& painter, Rect rect, Color ink);

private:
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
    bool m_filled, m_active = false, m_down = false, m_kbFocus = false;
    AnimatedFloat m_hover{0}, m_press{0}, m_spin{0}, m_scale{1}, m_fx{1}, m_morph{1};
    float m_presence = 1;
    Color m_tint{.r = -1, .g = 0, .b = 0, .a = 1};
    int m_fxKind = 0, m_clickFx = 0;
    bool m_morphOn = false;
    float m_spinDir = 0, m_spinTarget = 0;
};

// a horizontal slider with a value from 0 to 1 (the seek bar and the volume bar are this)
class Slider : public Widget {
public:
    Slider();
    void setEnabled(bool on);
    void paint(Painter& p) override;
    bool pointer(const PointerEvent& e) override;
    void hover(bool on) override;
    bool key(const KeyEvent& e) override;
    void focusChanged(bool f) override;
    void setValue(float v);  // from code (does not call onChange)
    float value() const { return m_value; }
    bool dragging() const { return m_drag; }
    std::function<void(float value, bool final)> onChange;  // final == false while dragging
    bool alwaysShowThumb = false;
    bool vertical = false;                        // value 0 at the bottom, 1 at the top
    float step = 0.05f;                           // keyboard step
    Color fill{.r = -1, .g = 0, .b = 0, .a = 1};  // r < 0: use the primary colour

private:
    void setFromX(float x, bool final);
    float len() const { return vertical ? m_bounds.h : m_bounds.w; }
    float axis(Point p) const { return vertical ? m_bounds.h - p.y : p.x; }
    float m_value = 0;
    bool m_drag = false, m_kbFocus = false;
    AnimatedFloat m_hover{0};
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
    bool systemIcon = false;         // the glyph is from Segoe Fluent Icons / MDL2 instead of the app's own icon font
    std::vector<MenuItem> children;  // nonempty: opens an adjacent submenu
};

// shows a context menu with its top-left at `at` (window DIPs); it closes when an item is chosen or you click elsewhere
void ShowMenu(const std::vector<MenuItem>& items, Point at);

struct DialogButton {
    std::wstring label;
    bool primary = false;
    std::function<void()> onClick;  // the dialog closes first
};
void ShowDialog(const std::wstring& title, const std::wstring& message, const std::vector<DialogButton>& buttons);
// asks for a line of text (a playlist name); onOk gets the text when it is not empty
void ShowTextDialog(const std::wstring& title, const std::wstring& placeholder, const std::wstring& initial,
                    const std::wstring& okLabel, std::function<void(const std::wstring&)> onOk);

}  // namespace cr
