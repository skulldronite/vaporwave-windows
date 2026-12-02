#pragma once
#include "core/App.h"
#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/Icons.h"
#include "ui/NowPlaying.h"
#include "ui/Shell.h"
#include "ui/TextInput.h"

namespace cr {
class NavButton : public Widget {
public:
    NavButton(std::wstring glyph, std::wstring label, std::function<void()> onClick)
        : m_glyph(std::move(glyph)), m_label(std::move(label)), onClick(std::move(onClick)) {
        focusable = true;
        height = 44;
        a11y.role = Role::Button;
        a11y.name = m_label;
    }
    Size measure(Size avail) override { return Size{.w = avail.w, .h = 44}; }
    void setSelected(bool on) {
        if (on != m_selected) {
            m_selected = on;
            m_sel.animateTo(on ? 1.0f : 0.0f, 160);
            invalidate();
        }
    }
    void setCompact(bool compact) {
        if (m_compact == compact) return;
        m_compact = compact;
        tooltip = compact ? m_label : L"";
        invalidate();
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect const r = localBounds();
        const float hv = m_hover.value(), sv = m_sel.value();
        Color const tint = pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1};
        p.fillRound(r, 14, WithAlpha(tint, 0.06f * hv * (1 - sv)));
        p.fillRound(r, 14, WithAlpha(pal.primary, pal.primarySoft.a * sv));
        if (m_kbFocus) p.strokeRound(r, 14, 2, pal.primary);
        TextStyle ic;
        ic.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        ic.size = 17;
        ic.trim = false;
        ic.align = m_compact ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING;
        auto const g = p.text().layout(m_glyph, ic, 28, 28);
        p.drawText(g.Get(), Point{.x = m_compact ? (r.w - 28) / 2 : 16, .y = 12}, Mix(pal.textDim, pal.primary, sv));
        if (!m_compact) {
            TextStyle ts;
            ts.size = 14.5f;
            ts.weight = 600;
            auto const l = p.text().layout(m_label, ts, r.w - 64);
            DWRITE_TEXT_METRICS tm{};
            l->GetMetrics(&tm);
            p.drawText(l.Get(), Point{.x = 52, .y = (r.h - tm.height) / 2}, Mix(pal.text, pal.primary, sv));
        }
        // the accent bar on the left edge of the selected row
        if (sv > 0.01f) p.fillRound(Rect{.x = 0, .y = r.h / 2 - 11 * sv, .w = 3, .h = 22 * sv}, 1.5f, pal.primary);
    }
    bool pointer(const PointerEvent& e) override {
        if (e.type == PointerEvent::Down && e.button == 1) {
            H()->setFocus(this);
            return true;
        }
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            if (onClick) onClick();
            return true;
        }
        return false;
    }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        H()->setCursor(on ? IDC_HAND : IDC_ARROW);
        invalidate();
    }
    bool key(const KeyEvent& e) override {
        if (e.vk == VK_RETURN || e.vk == VK_SPACE) {
            if (onClick) onClick();
            return true;
        }
        return false;
    }
    void focusChanged(bool f) override {
        m_kbFocus = f && H()->focusVisible();
        invalidate();
    }
    bool invokable() const override { return true; }
    void invoke() override {
        if (onClick) onClick();
    }
    std::function<void()> onClick;

private:
    std::wstring m_glyph, m_label;
    bool m_selected = false, m_kbFocus = false, m_compact = false;
    AnimatedFloat m_hover{0}, m_sel{0};
};

// The breakpoint uses the full body width in logical pixels, before the sidebar consumes its share.
class ShellBody : public Stack {
public:
    ShellBody(std::shared_ptr<Stack> sidebar, std::shared_ptr<Label> heading)
        : Stack(false), m_sidebar(std::move(sidebar)), m_heading(std::move(heading)) {
        flex = 1;
        cross = Align::Stretch;
        add(m_sidebar);
    }
    Size measure(Size avail) override {
        adapt(avail.w);
        return Stack::measure(avail);
    }
    void arrange(Rect rect) override {
        adapt(rect.w);
        Stack::arrange(rect);
    }

private:
    void adapt(float availableWidth) {
        bool const compact = availableWidth < 1120;
        m_sidebar->width = compact ? 76.0f : 232.0f;
        m_heading->visible = !compact;
        for (auto const& child : m_sidebar->children())
            if (auto* button = dynamic_cast<NavButton*>(child.get())) button->setCompact(compact);
    }
    std::shared_ptr<Stack> m_sidebar;
    std::shared_ptr<Label> m_heading;
};

// ------------------------------------------------------------------------------------------------ the page area
// a rounded panel; the visible page fades in when it changes
class PageHost : public Widget {
public:
    explicit PageHost(Shell* s) : m_shell(s) {
        a11y.role = Role::Pane;
        a11y.name = L"Content";
    }
    void paint(Painter& p) override {
        Rect const r = localBounds();
        p.fillRound(r, 20, Pal().container);
        float const a = m_shell->m_fade.value();
        p.pushClip(r);
        if (a < 0.999f) p.pushOpacity(a);
        paintChildren(p);
        if (a < 0.999f) p.popOpacity();
        p.popClip();
    }

private:
    Shell* m_shell;
};

}  // namespace cr
