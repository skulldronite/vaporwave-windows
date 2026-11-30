#pragma once

#include "core/App.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"

namespace cr::now_playing_detail {

Color& Accent();

// one row of the queue: grip, cover, title, artist, remove button
class QueueRow : public Widget {
public:
    QueueRow() {
        m_img = std::make_shared<ImageView>(8.0f);
        m_img->placeholder = mat::MusicNote;
        TextStyle t;
        t.size = 14;
        t.weight = 600;
        TextStyle s;
        s.size = 12.5f;
        m_title = std::make_shared<Label>(L"", t);
        m_sub = std::make_shared<Label>(L"", s, true);
        add(m_img);
        add(m_title);
        add(m_sub);
        a11y.role = Role::ListItem;
        focusable = true;
    }
    void arrange(Rect r) override {
        m_bounds = r;
        m_img->arrange(Rect{.x = 46, .y = 8, .w = 40, .h = 40});
        float const w = std::max(40.0f, r.w - 96 - 52);
        m_title->arrange(Rect{.x = 98, .y = 8, .w = w, .h = 20});
        m_sub->arrange(Rect{.x = 98, .y = 29, .w = w, .h = 18});
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        float const hv = m_hover.value();
        p.save();
        if (m_dragging) p.translate(0, m_dy);
        Rect const r = localBounds();
        if (m_dragging) {
            p.fillRound(Rect{.x = r.x - 2, .y = r.y - 2, .w = r.w + 4, .h = r.h + 4}, 14,
                        Color{.r = 0, .g = 0, .b = 0, .a = 0.25f});
            p.fillRound(r, 12, pal.highest);
        } else if (m_current)
            p.fillRound(r, 12, pal.primaryFaint);
        else if (hv > 0.01f)
            p.fillRound(
                r, 12,
                WithAlpha(pal.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1},
                          0.06f * hv));
        paintChildren(p);
        // grip (three short lines) and the remove cross
        Color const gc = WithAlpha(pal.textDim, 0.5f + 0.4f * hv);
        for (int i = 0; i < 3; ++i)
            p.fillRound(Rect{.x = 16, .y = 20 + static_cast<float>(i) * 5.0f, .w = 16, .h = 1.8f}, 0.9f, gc);
        if (hv > 0.01f && !m_dragging) {
            TextStyle ic;
            ic.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
            ic.size = 12;
            ic.trim = false;
            ic.align = DWRITE_TEXT_ALIGNMENT_CENTER;
            auto const l = p.text().layout(L"\xE711", ic, 32, 32);
            p.drawText(l.Get(), Point{.x = r.w - 44, .y = 16}, WithAlpha(m_overRemove ? pal.text : pal.textDim, hv));
        }
        p.restore();
        if (m_mark != 0)
            p.fillRound(Rect{.x = 8, .y = m_mark < 0 ? -2.0f : r.h, .w = r.w - 16, .h = 3}, 1.5f, pal.primary);
    }
    bool pointer(const PointerEvent& e) override {
        const bool inGrip = e.pos.x < 44;                 // the drag handle on the left
        const bool inRemove = e.pos.x > m_bounds.w - 52;  // the remove button on the right
        if (e.type == PointerEvent::Move && !m_dragging) {
            bool const over = inRemove;
            if (over != m_overRemove) {
                m_overRemove = over;
                invalidate();
            }
            return false;
        }
        if (m_dragging) {
            if (e.type == PointerEvent::Move) {
                m_dy = e.pos.y - m_grabY;
                invalidate();
                if (dragMove) dragMove(m_pos, m_dy);
                return true;
            }
            if (e.type == PointerEvent::Up) {
                m_dragging = false;
                H()->capture(nullptr);
                invalidate();
                if (dragEnd) dragEnd(m_pos, m_dy);
                m_dy = 0;
                return true;
            }
            return true;
        }
        if (e.type == PointerEvent::Down && e.button == 1) {
            if (inGrip) {
                m_dragging = true;
                m_grabY = e.pos.y;
                m_dy = 0;
                H()->capture(this);
                invalidate();
                return true;
            }
            return true;
        }
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            if (inRemove) {
                if (onRemove) onRemove(m_pos);
            } else if (onPlay)
                onPlay(m_pos);
            return true;
        }
        return false;
    }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        if (!on) m_overRemove = false;
        invalidate();
    }
    void setData(int pos, const vw::Track* t, bool current) {
        m_pos = pos;
        m_current = current;
        ItemData d;
        if (t != nullptr) {
            m_title->setTextNoLayout(Wide(t->title));
            m_sub->setTextNoLayout(Wide(t->artist));
            FillCover(d, *t, 96);
            a11y.name = Wide(t->title) + L", " + Wide(t->artist);
        } else {
            m_title->setTextNoLayout(L"");
            m_sub->setTextNoLayout(L"");
        }
        const Color highlight = Accent().r >= 0 ? Accent() : Pal().primary;
        m_title->setColor(current ? highlight : Pal().text);
        m_img->noArt = d.imageKey.empty();
        m_img->setBitmap(nullptr);
        m_mark = 0;
        m_dragging = false;
        m_dy = 0;
        if (!d.imageKey.empty()) {
            std::weak_ptr<ImageView> const wk = m_img;
            std::string const key = d.imageKey;
            int const token = ++m_token;
            if (auto const b = H()->images().peek(key))
                m_img->setBitmap(b);
            else {
                std::weak_ptr<QueueRow> const self = std::static_pointer_cast<QueueRow>(shared_from_this());
                H()->images().request(key, d.imageLoader, [self, wk, key = key, token]() {
                    auto const s = self.lock();
                    if (s && s->m_token == token)
                        if (auto const v = wk.lock()) v->setBitmap(H()->images().peek(key));
                });
            }
        }
        invalidate();
    }
    void setMark(int m) {
        if (m != m_mark) {
            m_mark = m;
            invalidate();
        }
    }  // -1: drop line above, +1: below
    int pos() const { return m_pos; }
    std::function<void(int)> onPlay, onRemove;
    std::function<void(int, float)> dragMove, dragEnd;

private:
    std::shared_ptr<ImageView> m_img;
    std::shared_ptr<Label> m_title, m_sub;
    AnimatedFloat m_hover{0};
    int m_pos = 0, m_mark = 0, m_token = 0;
    float m_dy = 0, m_grabY = 0;
    bool m_current = false, m_dragging = false, m_overRemove = false;
};

class LyricRow : public Widget {
public:
    LyricRow() { a11y.role = Role::ListItem; }
    void paint(Painter& p) override {
        TextStyle s;
        s.size = m_active ? 22.0f : 19.0f;
        s.weight = m_active ? 700 : 500;
        s.trim = false;
        auto const l = p.text().layout(m_text, s, std::max(10.0f, m_bounds.w - 32));
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        float const hv = m_hover.value();
        const Color highlight = Accent().r >= 0 ? Accent() : Pal().primary;
        const Color c = m_active ? highlight : WithAlpha(Pal().textDim, 0.55f + 0.35f * hv);
        p.drawText(l.Get(), Point{.x = 16, .y = (m_bounds.h - tm.height) / 2}, c);
    }
    bool pointer(const PointerEvent& e) override {
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            if (onClick) onClick(m_index);
            return true;
        }
        return e.type == PointerEvent::Down && e.button == 1;
    }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        H()->setCursor(on ? IDC_HAND : IDC_ARROW);
        invalidate();
    }
    void setLine(int index, const std::wstring& text, bool active) {
        m_index = index;
        m_text = text;
        m_active = active;
        a11y.name = text;
        invalidate();
    }
    std::function<void(int)> onClick;

private:
    std::wstring m_text;
    int m_index = 0;
    bool m_active = false;
    AnimatedFloat m_hover{0};
};

}  // namespace cr::now_playing_detail
