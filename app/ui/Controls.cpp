#include "ui/Controls.h"

#include "ui/TextInput.h"

#include <algorithm>
#include <cwchar>

namespace cr {

// ------------------------------------------------------------------------------------------------ IconButton
IconButton::IconButton(std::wstring glyph, float iconSize, float box, std::function<void()> click, bool filled,
                       const wchar_t* family)
    : onClick(std::move(click)), m_glyph(std::move(glyph)), m_family(family), m_icon(iconSize), m_box(box),
      m_filled(filled) {
    focusable = true;
    width = box;
    height = box;
    a11y.role = Role::Button;
}
void IconButton::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect r = localBounds();
    float hv = m_hover.value(), pr = m_press.value();
    float rad = r.w / 2;
    Color pc = m_tint.r >= 0 ? m_tint : pal.primary;
    Color onPc =
        m_tint.r >= 0 ? (Luminance(pc) > 0.38f ? Color{0.08f, 0.04f, 0.08f, 1} : Color{1, 1, 1, 1}) : pal.onPrimary;
    if (m_filled) {
        p.fillRound(r, rad, pc);
        p.fillRound(r, rad, WithAlpha(onPc, 0.10f * hv + 0.14f * pr));
    } else {
        Color tint = pal.dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1};
        if (m_active) p.fillRound(r, rad, WithAlpha(pc, pal.primarySoft.a));
        p.fillRound(r, rad, WithAlpha(tint, 0.08f * hv + 0.08f * pr));
    }
    if (m_kbFocus) p.strokeRound(Rect{-3, -3, r.w + 6, r.h + 6}, rad + 3, 2, pal.primary);
    TextStyle s;
    s.family = m_family;
    if (wcscmp(m_family, L"Segoe Fluent Icons") == 0 && !H()->text().hasSystemFont(L"Segoe Fluent Icons"))
        s.family = L"Segoe MDL2 Assets";  // Windows 10 only has the older one
    s.size = m_icon;
    s.trim = false;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    Color fg = m_filled ? onPc : (m_active ? pc : pal.text);
    if (!a11y.enabled) fg = WithAlpha(fg, 0.4f);
    // the icon's own motion: press shrink + spring back, and the one-shot effects
    float sc = m_scale.value() * m_presence, sx = 1, rot = 0;
    float u = m_fx.value();
    if (u < 1.0f) {
        if (m_fxKind == (int)Fx::Bump) {  // grow to 125% in 120 ms, then a bouncy spring back to 100%
            const float split = 120.0f / 520.0f;
            sc *= u < split ? 1.0f + 0.25f * EaseFastOutSlowIn(u / split)
                            : 1.0f + 0.25f * (1.0f - EaseSpring((u - split) / (1 - split)));
        } else if (m_fxKind == (int)Fx::Flip) {  // a full turn about the vertical axis
            sx = std::cos(6.2831853f * EaseFastOutSlowIn(u));
        } else {  // the heart: starts small and tilted, springs to size and upright
            sc *= 1.0f - 0.5f * (1.0f - EaseSpring(std::min(1.0f, u * 1100.0f / 500.0f)));
            rot = -20.0f * (1.0f - EaseSpring(u));
        }
    }
    p.save();
    if (sc != 1.0f || sx != 1.0f) p.scale(sc * sx, sc, r.w / 2, r.h / 2);
    if (rot != 0.0f) p.rotate(rot, r.w / 2, r.h / 2);
    if (m_spinDir != 0) p.rotate(m_spin.value(), r.w / 2, r.h / 2);
    Color ink = WithAlpha(fg, fg.a * (1.0f - 0.25f * pr) * m_presence);
    if (m_morphOn) {
        // two bars <-> one triangle, drawn in a 24-unit box
        float t = m_morph.value(), k = m_icon / 24.0f, ox = (r.w - m_icon) / 2, oy = (r.h - m_icon) / 2;
        static const float q1p[4][2] = {{4, 3}, {10, 3}, {10, 21}, {4, 21}},
                           q1t[4][2] = {{7, 3}, {7, 12}, {19, 12}, {19, 12}};
        static const float q2p[4][2] = {{20, 3}, {20, 21}, {14, 21}, {14, 3}},
                           q2t[4][2] = {{19, 12}, {19, 12}, {7, 21}, {7, 12}};
        for (int which = 0; which < 2; ++which) {
            std::vector<Point> pts;
            for (int i = 0; i < 4; ++i) {
                float px = which ? q2p[i][0] + (q2t[i][0] - q2p[i][0]) * t : q1p[i][0] + (q1t[i][0] - q1p[i][0]) * t;
                float py = which ? q2p[i][1] + (q2t[i][1] - q2p[i][1]) * t : q1p[i][1] + (q1t[i][1] - q1p[i][1]) * t;
                pts.push_back(Point{ox + px * k, oy + py * k});
            }
            p.fillPolygon(pts, ink);
        }
    } else {
        auto l = p.text().layout(m_glyph, s, r.w, r.h);
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        p.drawText(l.Get(), Point{0, (r.h - tm.height) / 2}, ink);
    }
    p.restore();
    if (!m_badge.empty()) {
        TextStyle b;
        b.size = 9.5f;
        b.weight = 800;
        b.trim = false;
        b.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        auto bl = p.text().layout(m_badge, b, r.w, 16);
        DWRITE_TEXT_METRICS bm{};
        bl->GetMetrics(&bm);
        p.drawText(bl.Get(), Point{0, (r.h - bm.height) / 2}, fg);
    }
}
bool IconButton::pointer(const PointerEvent& e) {
    if (e.button == 1 && e.type == PointerEvent::Down) {
        m_down = true;
        m_press.animateTo(1, 70);
        m_scale.animateTo(m_filled || m_icon >= 24 ? 0.82f : 0.93f, 90);
        H()->capture(this);
        H()->setFocus(this);
        invalidate();
        return true;
    }
    if (e.button == 1 && e.type == PointerEvent::Up && m_down) {
        m_down = false;
        m_press.animateTo(0, 160);
        m_scale.animateTo(1, 450, EaseSpring);
        H()->capture(nullptr);
        invalidate();
        if (localBounds().contains(e.pos)) fire();
        return true;
    }
    return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
}
void IconButton::play(Fx fx) {
    m_fxKind = (int)fx;
    m_fx.set(0);
    m_fx.animateTo(1, fx == Fx::Bump ? 520.0f : fx == Fx::Flip ? 400.0f : 1100.0f, EaseLinear);
    invalidate();
}
void IconButton::enableMorph(bool playing) {
    m_morphOn = true;
    m_morph.set(playing ? 0.0f : 1.0f);
}  // 0 = the pause bars (playing), 1 = the play triangle
void IconButton::setPlaying(bool playing, bool animate) {
    if (animate)
        m_morph.animateTo(playing ? 0.0f : 1.0f, 260);
    else
        m_morph.set(playing ? 0.0f : 1.0f);
    invalidate();
}
void IconButton::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}
bool IconButton::key(const KeyEvent& e) {
    if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
        fire();
        return true;
    }
    return false;
}
void IconButton::focusChanged(bool f) {
    m_kbFocus = f && H()->focusVisible();
    invalidate();
}

// ------------------------------------------------------------------------------------------------ Slider
Slider::Slider() {
    focusable = true;
    height = 24;
    a11y.role = Role::Slider;
    a11y.name = L"Slider";
}
void Slider::setValue(float v) {
    v = std::clamp(v, 0.0f, 1.0f);
    if (v == m_value) return;
    m_value = v;
    invalidate();
}
void Slider::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect r = localBounds();
    float hv = m_hover.value();
    float th = 4 + 2 * hv;  // the track thickens a little on hover
    Color f = fill.r < 0 ? pal.primary : fill;
    float showThumb = alwaysShowThumb ? 1.0f : std::max(hv, m_drag ? 1.0f : 0.0f);
    float rad = (6.0f + 1.5f * (m_drag ? 1.0f : 0.0f)) * (alwaysShowThumb ? 1.0f : std::max(0.4f, showThumb));
    if (vertical) {
        float cx = r.w / 2, y = r.h * (1 - m_value);
        p.fillRound(Rect{cx - th / 2, 0, th, r.h}, th / 2, WithAlpha(pal.text, 0.16f));
        p.fillRound(Rect{cx - th / 2, std::min(y, r.h - th), th, std::max(th, r.h - y)}, th / 2, f);
        if (showThumb > 0.01f || m_kbFocus) {
            float ty = std::clamp(y, rad, r.h - rad);
            p.fillEllipse(Point{cx, ty}, rad, rad, pal.dark ? Color{1, 1, 1, 1} : f);
            if (m_kbFocus)
                p.strokeRound(Rect{cx - rad - 3, ty - rad - 3, 2 * rad + 6, 2 * rad + 6}, rad + 3, 2, pal.primary);
        }
        return;
    }
    float cy = r.h / 2;
    Rect track{0, cy - th / 2, r.w, th};
    p.fillRound(track, th / 2, WithAlpha(pal.text, 0.16f));
    float x = r.w * m_value;
    p.fillRound(Rect{0, cy - th / 2, std::max(th, x), th}, th / 2, f);
    if (showThumb > 0.01f || m_kbFocus) {
        p.fillEllipse(Point{std::clamp(x, rad, r.w - rad), cy}, rad, rad, pal.dark ? Color{1, 1, 1, 1} : f);
        if (m_kbFocus)
            p.strokeRound(Rect{x - rad - 3, cy - rad - 3, 2 * rad + 6, 2 * rad + 6}, rad + 3, 2, pal.primary);
    }
}
void Slider::setFromX(float x, bool final) {
    float v = std::clamp(x / std::max(1.0f, len()), 0.0f, 1.0f);
    m_value = v;
    invalidate();
    if (onChange) onChange(v, final);
}
bool Slider::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Down && e.button == 1) {
        m_drag = true;
        H()->capture(this);
        H()->setFocus(this);
        setFromX(axis(e.pos), false);
        return true;
    }
    if (e.type == PointerEvent::Move && m_drag) {
        setFromX(axis(e.pos), false);
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && m_drag) {
        m_drag = false;
        H()->capture(nullptr);
        setFromX(axis(e.pos), true);
        return true;
    }
    if (e.type == PointerEvent::Wheel) {
        setFromX(len() * std::clamp(m_value + e.wheel * step, 0.0f, 1.0f), true);
        return true;
    }
    return false;
}
void Slider::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}
bool Slider::key(const KeyEvent& e) {
    if (e.vk == VK_LEFT || e.vk == VK_DOWN) {
        setFromX(len() * std::clamp(m_value - step, 0.0f, 1.0f), true);
        return true;
    }
    if (e.vk == VK_RIGHT || e.vk == VK_UP) {
        setFromX(len() * std::clamp(m_value + step, 0.0f, 1.0f), true);
        return true;
    }
    return false;
}
void Slider::focusChanged(bool f) {
    m_kbFocus = f && H()->focusVisible();
    invalidate();
}

// ------------------------------------------------------------------------------------------------ Switch
Switch::Switch(bool on) : m_on(on), m_t(on ? 1.0f : 0.0f) {
    focusable = true;
    a11y.role = Role::CheckBox;
    a11y.name = L"Switch";
}
void Switch::set(bool on, bool animate) {
    m_on = on;
    if (animate)
        m_t.animateTo(on ? 1.0f : 0.0f, 160);
    else
        m_t.set(on ? 1.0f : 0.0f);
    invalidate();
}
void Switch::toggle() {
    set(!m_on);
    if (onChange) onChange(m_on);
}
void Switch::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect r = localBounds();
    float t = m_t.value(), hv = m_hover.value();
    Color off = WithAlpha(pal.text, 0.22f);
    p.fillRound(r, r.h / 2, Mix(off, pal.primary, t));
    if (t < 0.99f) p.strokeRound(r, r.h / 2, 1.5f, WithAlpha(pal.outline, 0.9f * (1 - t)));
    float rad = 7.0f + 2.0f * t + 1.0f * hv;
    float x = r.h / 2 + (r.w - r.h) * t;
    p.fillEllipse(Point{x, r.h / 2}, rad, rad, Mix(pal.outline, pal.onPrimary, t));
    if (m_kbFocus) p.strokeRound(Rect{-3, -3, r.w + 6, r.h + 6}, r.h / 2 + 3, 2, pal.primary);
}
bool Switch::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Down && e.button == 1) {
        H()->setFocus(this);
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
        toggle();
        return true;
    }
    return false;
}
bool Switch::key(const KeyEvent& e) {
    if (e.vk == VK_SPACE || e.vk == VK_RETURN) {
        toggle();
        return true;
    }
    return false;
}
void Switch::focusChanged(bool f) {
    m_kbFocus = f && H()->focusVisible();
    invalidate();
}
void Switch::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 110);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}

// ------------------------------------------------------------------------------------------------ Menu
namespace {

class MenuWidget : public Widget {
public:
    explicit MenuWidget(std::vector<MenuItem> items) : m_items(std::move(items)) {
        a11y.role = Role::Menu;
        a11y.name = L"Menu";
    }
    Size measure(Size) override {
        float w = 0, h = 8;
        TextStyle s;
        s.size = 14;
        s.trim = false;
        for (auto& it : m_items) {
            if (it.separator) {
                h += 9;
                continue;
            }
            auto a = H()->text().measure(it.label, s);
            float sc =
                it.shortcut.empty() ? 0 : H()->text().measure(it.shortcut, s).widthIncludingTrailingWhitespace + 28;
            w = std::max(w, 44 + a.widthIncludingTrailingWhitespace + sc + 24);
            h += 36;
        }
        return Size{std::max(w, 180.0f), h};
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect r = localBounds();
        p.fillRound(r, 14, pal.highest);
        p.strokeRound(r, 14, 1, WithAlpha(pal.outlineVar, 0.8f));
        TextStyle s;
        s.size = 14;
        s.trim = false;
        TextStyle ic;
        ic.family = L"Vaporwave Icons";
        ic.size = 18;
        ic.trim = false;
        float y = 4;
        for (size_t i = 0; i < m_items.size(); ++i) {
            auto& it = m_items[i];
            if (it.separator) {
                p.fillRect(Rect{14, y + 4, r.w - 28, 1}, WithAlpha(pal.outline, 0.35f));
                y += 9;
                continue;
            }
            Rect row{4, y, r.w - 8, 36};
            if ((int)i == m_hot && it.enabled) p.fillRound(row, 9, pal.hover);
            Color fg =
                it.enabled ? (it.checked && !it.glyph.empty() ? pal.primary : pal.text) : WithAlpha(pal.text, 0.4f);
            if (!it.glyph.empty()) {
                TextStyle ics = ic;
                if (it.systemIcon) {
                    ics.family =
                        H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
                    ics.size = 16;
                }
                auto g = p.text().layout(it.glyph, ics, 24, 24);
                p.drawText(g.Get(), Point{16, y + (it.systemIcon ? 8.0f : 6.0f)},
                           it.checked ? pal.primary : (it.enabled ? pal.textDim : WithAlpha(pal.textDim, 0.4f)));
            } else if (it.checked) {
                auto g = p.text().layout(L"✓", s, 24, 24);
                p.drawText(g.Get(), Point{18, y + 7}, pal.primary);
            }
            auto l = p.text().layout(it.label, s, r.w - 60);
            DWRITE_TEXT_METRICS tm{};
            l->GetMetrics(&tm);
            p.drawText(l.Get(), Point{44, y + (36 - tm.height) / 2}, fg);
            if (!it.shortcut.empty()) {
                TextStyle sh = s;
                sh.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
                auto q = p.text().layout(it.shortcut, sh, r.w - 32);
                p.drawText(q.Get(), Point{16, y + (36 - tm.height) / 2}, pal.textDim);
            }
            y += 36;
        }
    }
    bool pointer(const PointerEvent& e) override {
        int idx = indexAt(e.pos.y);
        if (e.type == PointerEvent::Move) {
            if (idx != m_hot) {
                m_hot = idx;
                invalidate();
            }
            return true;
        }
        if (e.type == PointerEvent::Up && e.button == 1 && idx >= 0 && m_items[idx].enabled) {
            auto cb = m_items[idx].onClick;
            H()->closePopups();
            if (cb) cb();
            return true;
        }
        return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
    }
    void hover(bool on) override {
        if (!on && m_hot != -1) {
            m_hot = -1;
            invalidate();
        }
    }
    bool key(const KeyEvent& e) override {
        auto step = [&](int d) {
            int n = (int)m_items.size();
            for (int k = 0, i = m_hot; k < n; ++k) {
                i = (i + d + n) % n;
                if (!m_items[i].separator && m_items[i].enabled) {
                    m_hot = i;
                    break;
                }
            }
            invalidate();
        };
        if (e.vk == VK_DOWN) {
            if (m_hot < 0) m_hot = -1;
            step(1);
            return true;
        }
        if (e.vk == VK_UP) {
            if (m_hot < 0) m_hot = 0;
            step(-1);
            return true;
        }
        if ((e.vk == VK_RETURN || e.vk == VK_SPACE) && m_hot >= 0) {
            auto cb = m_items[m_hot].onClick;
            H()->closePopups();
            if (cb) cb();
            return true;
        }
        return false;
    }

private:
    int indexAt(float y) const {
        float yy = 4;
        for (size_t i = 0; i < m_items.size(); ++i) {
            const float h = m_items[i].separator ? 9.0f : 36.0f;
            if (y >= yy && y < yy + h) return m_items[i].separator ? -1 : (int)i;
            yy += h;
        }
        return -1;
    }
    std::vector<MenuItem> m_items;
    int m_hot = -1;
};

class DialogWidget : public Widget {
public:
    DialogWidget(std::wstring title, std::wstring message, std::vector<DialogButton> buttons)
        : m_title(std::move(title)), m_msg(std::move(message)) {
        a11y.role = Role::Pane;
        a11y.name = m_title;
        auto row = std::make_shared<Stack>(false);
        row->spacing = 8;
        for (auto& b : buttons) {
            auto cb = b.onClick;
            row->add(std::make_shared<Button>(
                b.label,
                [cb] {
                    H()->closePopups();
                    if (cb) cb();
                },
                b.primary));
        }
        m_row = row;
        add(row);
    }
    Size measure(Size) override {
        auto m = H()->text().measure(m_msg, bodyStyle(), 372);
        return Size{420, 24 + 28 + 12 + std::ceil(m.height) + 24 + 40 + 20};
    }
    void arrange(Rect r) override {
        m_bounds = r;
        Size d = m_row->desired(Size{r.w, 40});
        m_row->arrange(Rect{r.w - 24 - d.w, r.h - 20 - 40, d.w, 40});
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect r = localBounds();
        p.fillRound(r, 22, pal.container);
        p.strokeRound(r, 22, 1, WithAlpha(pal.outlineVar, 0.8f));
        TextStyle t;
        t.size = 20;
        t.weight = 700;
        t.trim = false;
        auto l = p.text().layout(m_title, t, r.w - 48);
        p.drawText(l.Get(), Point{24, 22}, pal.text);
        auto b = p.text().layout(m_msg, bodyStyle(), 372);
        p.drawText(b.Get(), Point{24, 62}, pal.textDim);
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }

private:
    static TextStyle bodyStyle() {
        TextStyle s;
        s.size = 14;
        s.trim = false;
        return s;
    }
    std::wstring m_title, m_msg;
    std::shared_ptr<Stack> m_row;
};

}  // namespace

namespace {
class TextDialogWidget : public Widget {
public:
    TextDialogWidget(std::wstring title, std::wstring placeholder, std::wstring initial, std::wstring okLabel,
                     std::function<void(const std::wstring&)> onOk)
        : m_title(std::move(title)), m_onOk(std::move(onOk)) {
        a11y.role = Role::Pane;
        a11y.name = m_title;
        m_input = std::make_shared<TextInput>(placeholder);
        m_input->width = 372;
        m_input->searchIcon = false;
        m_input->a11y.name = m_title;
        m_input->setText(initial);
        auto submit = [this] {
            std::wstring t = m_input->text();
            auto cb = m_onOk;
            while (!t.empty() && t.back() == L' ')
                t.pop_back();
            if (t.empty()) return;
            H()->closePopups();
            if (cb) cb(t);
        };
        m_input->onSubmit = [submit](const std::wstring&) { submit(); };
        m_input->onEscape = [] { H()->closePopups(); };
        m_row = std::make_shared<Stack>(false);
        m_row->spacing = 8;
        m_row->add(std::make_shared<Button>(L"Cancel", [] { H()->closePopups(); }, false));
        m_row->add(std::make_shared<Button>(okLabel, submit, true));
        add(m_input);
        add(m_row);
    }
    std::shared_ptr<TextInput> input() const { return m_input; }
    Size measure(Size) override { return Size{420, 24 + 28 + 18 + 40 + 24 + 40 + 20}; }
    void arrange(Rect r) override {
        m_bounds = r;
        m_input->arrange(Rect{24, 66, r.w - 48, 40});
        Size d = m_row->desired(Size{r.w, 40});
        m_row->arrange(Rect{r.w - 24 - d.w, r.h - 20 - 40, d.w, 40});
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect r = localBounds();
        p.fillRound(r, 22, pal.container);
        p.strokeRound(r, 22, 1, WithAlpha(pal.outlineVar, 0.8f));
        TextStyle t;
        t.size = 20;
        t.weight = 700;
        t.trim = false;
        auto l = p.text().layout(m_title, t, r.w - 48);
        p.drawText(l.Get(), Point{24, 22}, pal.text);
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }

private:
    std::wstring m_title;
    std::function<void(const std::wstring&)> m_onOk;
    std::shared_ptr<TextInput> m_input;
    std::shared_ptr<Stack> m_row;
};
}  // namespace

void ShowTextDialog(const std::wstring& title, const std::wstring& placeholder, const std::wstring& initial,
                    const std::wstring& okLabel, std::function<void(const std::wstring&)> onOk) {
    auto d = std::make_shared<TextDialogWidget>(title, placeholder, initial, okLabel, std::move(onOk));
    H()->showPopup(d, Point{-1, -1}, true);
    d->input()->focusField();
}

void ShowMenu(const std::vector<MenuItem>& items, Point at) {
    auto m = std::make_shared<MenuWidget>(items);
    H()->showPopup(m, at, false);
    H()->setFocus(m.get());
}
void ShowDialog(const std::wstring& title, const std::wstring& message, const std::vector<DialogButton>& buttons) {
    auto d = std::make_shared<DialogWidget>(title, message, buttons);
    H()->showPopup(d, Point{-1, -1}, true);  // negative: centred
}

}  // namespace cr
