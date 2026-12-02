#pragma once

#include "core/App.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"

namespace cr::now_playing_detail {

Color& Accent();

class QueueGrip : public Widget {
public:
    QueueGrip() {
        focusable = true;
        a11y.role = Role::Button;
        a11y.name = L"Reorder queue item";
        a11y.description = L"Drag to reorder, or use Alt+Up and Alt+Down.";
        tooltip = L"Drag to reorder";
    }
    void paint(Painter& painter) override {
        float const hover = m_hover.value();
        Color const ink = WithAlpha(Pal().textDim, 0.25f + 0.65f * hover);
        for (int line = 0; line < 3; ++line)
            painter.fillRound(Rect{.x = (m_bounds.w - 16) / 2,
                                   .y = m_bounds.h / 2 - 5 + static_cast<float>(line) * 5,
                                   .w = 16,
                                   .h = 1.8f},
                              0.9f, ink);
        if (H()->focus() == this && H()->focusVisible()) painter.strokeRound(localBounds(), 8, 2, Pal().primary);
    }
    bool pointer(const PointerEvent& event) override {
        if (event.type == PointerEvent::Down && event.button == 1) H()->setFocus(this);
        return onPointer && onPointer(event);
    }
    bool key(const KeyEvent& event) override {
        if (event.alt && (event.vk == VK_UP || event.vk == VK_DOWN)) {
            if (onStep) onStep(event.vk == VK_UP ? -1 : 1);
            return true;
        }
        return false;
    }
    void focusChanged(bool) override { invalidate(); }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        H()->setCursor(on ? IDC_SIZENS : IDC_ARROW);
        invalidate();
    }
    std::function<bool(const PointerEvent&)> onPointer;
    std::function<void(int)> onStep;

private:
    AnimatedFloat m_hover{0};
};

// Cover and names on the left, remove and drag handle on the right.
class QueueRow : public Widget {
public:
    QueueRow() {
        m_img = std::make_shared<ImageView>(8.0f);
        m_img->placeholder = mat::MusicNote;
        TextStyle title;
        title.size = 14;
        title.weight = 600;
        TextStyle subtitle;
        subtitle.size = 12.5f;
        m_title = std::make_shared<Label>(L"", title);
        m_sub = std::make_shared<Label>(L"", subtitle, true);
        m_remove = std::make_shared<IconButton>(
            L"\xE711", 12.0f, 32.0f,
            [this] {
                if (onRemove) onRemove(m_pos);
            },
            false, L"Segoe Fluent Icons");
        m_remove->a11y.name = L"Remove from queue";
        m_remove->tooltip = L"Remove from queue";
        m_grip = std::make_shared<QueueGrip>();
        m_grip->onPointer = [this](const PointerEvent& event) {
            PointerEvent forwarded = event;
            forwarded.pos.x += m_grip->bounds().x;
            forwarded.pos.y += m_grip->bounds().y;
            return pointer(forwarded);
        };
        m_grip->onStep = [this](int step) {
            if (dragEnd) dragEnd(m_pos, static_cast<float>(step) * 58);
        };
        for (auto const& child :
             std::initializer_list<std::shared_ptr<Widget>>{m_img, m_title, m_sub, m_remove, m_grip})
            add(child);
        a11y.role = Role::ListItem;
        focusable = true;
    }
    void arrange(Rect rect) override {
        m_bounds = rect;
        m_img->arrange(Rect{.x = 10, .y = 8, .w = 40, .h = 40});
        float const textWidth = std::max(1.0f, rect.w - 150);
        m_title->arrange(Rect{.x = 62, .y = 8, .w = textWidth, .h = 20});
        m_sub->arrange(Rect{.x = 62, .y = 29, .w = textWidth, .h = 18});
        m_remove->arrange(Rect{.x = rect.w - 80, .y = 12, .w = 32, .h = 32});
        m_grip->arrange(Rect{.x = rect.w - 40, .y = 8, .w = 32, .h = 40});
    }
    void paint(Painter& painter) override {
        const Palette& palette = Pal();
        float const hover = m_hover.value();
        painter.save();
        if (m_dragging) painter.translate(0, m_dy);
        Rect const rect = localBounds();
        if (m_dragging) {
            painter.fillRound(Rect{.x = -2, .y = -2, .w = rect.w + 4, .h = rect.h + 4}, 14,
                              Color{.r = 0, .g = 0, .b = 0, .a = 0.25f});
            painter.fillRound(rect, 12, palette.highest);
        } else if (m_current) {
            painter.fillRound(rect, 12, palette.primaryFaint);
        } else if (hover > 0.01f) {
            Color const tint =
                palette.dark ? Color{.r = 1, .g = 1, .b = 1, .a = 1} : Color{.r = 0, .g = 0, .b = 0, .a = 1};
            painter.fillRound(rect, 12, WithAlpha(tint, 0.06f * hover));
        }
        if (H()->focus() == this && H()->focusVisible()) painter.strokeRound(rect, 12, 2, palette.primary);
        float presence = H()->focus() == m_remove.get() ? 1.0f : hover;
        if (m_dragging) presence = 0;
        m_remove->setPresence(presence);
        paintChildren(painter);
        painter.restore();
        if (m_mark != 0)
            painter.fillRound(Rect{.x = 8, .y = m_mark < 0 ? -2.0f : rect.h, .w = rect.w - 16, .h = 3}, 1.5f,
                              palette.primary);
    }
    bool pointer(const PointerEvent& event) override {
        if (m_dragging) {
            if (event.type == PointerEvent::Move) {
                m_dy = event.pos.y - m_grabY;
                invalidate();
                if (dragMove) dragMove(m_pos, m_dy);
            } else if (event.type == PointerEvent::Up) {
                m_dragging = false;
                H()->capture(nullptr);
                float const delta = m_dy;
                m_dy = 0;
                invalidate();
                if (dragEnd) dragEnd(m_pos, delta);
            }
            return true;
        }
        if (event.type == PointerEvent::Down && event.button == 1) {
            if (m_grip->bounds().contains(event.pos)) {
                m_dragging = true;
                m_grabY = event.pos.y;
                m_dy = 0;
                H()->capture(this);
            } else {
                m_pressed = true;
                H()->setFocus(this);
            }
            invalidate();
            return true;
        }
        if (event.type == PointerEvent::Up && event.button == 1 && m_pressed) {
            m_pressed = false;
            if (localBounds().contains(event.pos) && onPlay) onPlay(m_pos);
            return true;
        }
        return false;
    }
    bool key(const KeyEvent& event) override {
        if (event.vk == VK_RETURN || event.vk == VK_SPACE) {
            invoke();
            return true;
        }
        return false;
    }
    void focusChanged(bool) override { invalidate(); }
    bool invokable() const override { return static_cast<bool>(onPlay); }
    void invoke() override {
        if (onPlay) onPlay(m_pos);
    }
    void hover(bool on) override {
        if (!on) m_pressed = false;
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        invalidate();
    }
    void setData(int position, const vw::Track* track, bool current) {
        if (m_dragging) H()->capture(nullptr);
        m_pos = position;
        m_current = current;
        ItemData data;
        if (track != nullptr) {
            m_title->setTextNoLayout(Wide(track->title));
            m_sub->setTextNoLayout(Wide(track->artist));
            FillCover(data, *track, 96);
            a11y.name = Wide(track->title) + L", " + Wide(track->artist);
        } else {
            m_title->setTextNoLayout(L"(missing file)");
            m_sub->setTextNoLayout(L"");
            a11y.name = L"(missing file)";
        }
        Color const highlight = Accent().r >= 0 ? Accent() : Pal().primary;
        m_title->setColor(current ? highlight : Pal().text);
        m_img->noArt = data.imageKey.empty();
        m_img->setBitmap(nullptr);
        m_mark = 0;
        m_dragging = m_pressed = false;
        m_dy = 0;
        int const token = ++m_token;
        if (!data.imageKey.empty()) {
            std::weak_ptr<ImageView> const image = m_img;
            std::string const key = data.imageKey;
            if (auto const bitmap = H()->images().peek(key)) {
                m_img->setBitmap(bitmap);
            } else {
                std::weak_ptr<QueueRow> const self = std::static_pointer_cast<QueueRow>(shared_from_this());
                auto const requestedKey = std::make_shared<const std::string>(key);
                H()->images().request(key, data.imageLoader, [self, image, requestedKey, token] {
                    auto const row = self.lock();
                    if (row && row->m_token == token)
                        if (auto const view = image.lock()) view->setBitmap(H()->images().peek(*requestedKey));
                });
            }
        }
        invalidate();
    }
    void setMark(int mark) {
        if (mark != m_mark) {
            m_mark = mark;
            invalidate();
        }
    }
    int pos() const { return m_pos; }
    std::function<void(int)> onPlay, onRemove;
    std::function<void(int, float)> dragMove, dragEnd;

private:
    std::shared_ptr<ImageView> m_img;
    std::shared_ptr<Label> m_title, m_sub;
    std::shared_ptr<IconButton> m_remove;
    std::shared_ptr<QueueGrip> m_grip;
    AnimatedFloat m_hover{0};
    int m_pos = 0, m_mark = 0, m_token = 0;
    float m_dy = 0, m_grabY = 0;
    bool m_current = false, m_dragging = false, m_pressed = false;
};

class QueueClearButton : public Button {
public:
    explicit QueueClearButton(std::function<void()> click) : Button(L"\u2003 Clear upcoming", std::move(click)) {
        a11y.name = L"Clear upcoming";
    }
    void paint(Painter& painter) override {
        Button::paint(painter);
        TextStyle glyph;
        glyph.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
        glyph.size = 14;
        glyph.trim = false;
        auto const layout = painter.text().layout(L"\xE74D", glyph, 20);
        DWRITE_TEXT_METRICS metrics{};
        layout->GetMetrics(&metrics);
        painter.drawText(layout.Get(), Point{.x = 12, .y = (m_bounds.h - metrics.height) / 2}, Pal().textDim);
    }
};

}  // namespace cr::now_playing_detail
