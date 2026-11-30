#include "ui/Controls.h"
#include "ui/TextInput.h"

#include <algorithm>
#include <cwchar>
#include <utility>

namespace cr {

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
        for (auto const& it : m_items) {
            if (it.separator) {
                h += 9;
                continue;
            }
            auto const a = H()->text().measure(it.label, s);
            float const sc =
                it.shortcut.empty() ? 0 : H()->text().measure(it.shortcut, s).widthIncludingTrailingWhitespace + 28;
            w = std::max(w, 44 + a.widthIncludingTrailingWhitespace + sc + 24);
            h += 36;
        }
        return Size{.w = std::max(w, 180.0f), .h = h};
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect const r = localBounds();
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
            auto const& it = m_items[i];
            if (it.separator) {
                p.fillRect(Rect{.x = 14, .y = y + 4, .w = r.w - 28, .h = 1}, WithAlpha(pal.outline, 0.35f));
                y += 9;
                continue;
            }
            Rect const row{.x = 4, .y = y, .w = r.w - 8, .h = 36};
            if (std::cmp_equal(i, m_hot) && it.enabled) p.fillRound(row, 9, pal.hover);
            Color fg = it.checked && !it.glyph.empty() ? pal.primary : pal.text;
            if (!it.enabled) fg = WithAlpha(pal.text, 0.4f);
            if (!it.glyph.empty()) {
                TextStyle ics = ic;
                if (it.systemIcon) {
                    ics.family =
                        H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
                    ics.size = 16;
                }
                auto const g = p.text().layout(it.glyph, ics, 24, 24);
                Color glyphColor = it.enabled ? pal.textDim : WithAlpha(pal.textDim, 0.4f);
                if (it.checked) glyphColor = pal.primary;
                p.drawText(g.Get(), Point{.x = 16, .y = y + (it.systemIcon ? 8.0f : 6.0f)}, glyphColor);
            } else if (it.checked) {
                auto const g = p.text().layout(L"✓", s, 24, 24);
                p.drawText(g.Get(), Point{.x = 18, .y = y + 7}, pal.primary);
            }
            auto const l = p.text().layout(it.label, s, r.w - 60);
            DWRITE_TEXT_METRICS tm{};
            l->GetMetrics(&tm);
            p.drawText(l.Get(), Point{.x = 44, .y = y + (36 - tm.height) / 2}, fg);
            if (!it.shortcut.empty()) {
                TextStyle sh = s;
                sh.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
                auto const q = p.text().layout(it.shortcut, sh, r.w - 32);
                p.drawText(q.Get(), Point{.x = 16, .y = y + (36 - tm.height) / 2}, pal.textDim);
            }
            y += 36;
        }
    }
    bool pointer(const PointerEvent& e) override {
        int const idx = indexAt(e.pos.y);
        if (e.type == PointerEvent::Move) {
            if (idx != m_hot) {
                m_hot = idx;
                invalidate();
            }
            return true;
        }
        if (e.type == PointerEvent::Up && e.button == 1 && idx >= 0 && m_items[idx].enabled) {
            auto const cb = m_items[idx].onClick;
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
        auto const step = [&](int d) {
            int const n = static_cast<int>(m_items.size());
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
            m_hot = std::max(m_hot, 0);
            step(-1);
            return true;
        }
        if ((e.vk == VK_RETURN || e.vk == VK_SPACE) && m_hot >= 0) {
            auto const cb = m_items[m_hot].onClick;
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
            if (y >= yy && y < yy + h) return m_items[i].separator ? -1 : static_cast<int>(i);
            yy += h;
        }
        return -1;
    }
    std::vector<MenuItem> m_items;
    int m_hot = -1;
};

}  // namespace

void ShowMenu(const std::vector<MenuItem>& items, Point at) {
    auto const m = std::make_shared<MenuWidget>(items);
    H()->showPopup(m, at, false);
    H()->setFocus(m.get());
}
}  // namespace cr
