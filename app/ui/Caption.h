#pragma once
#include <cstdint>
// The title bar: the app's own caption with the window buttons. Windows still thinks of it as the real caption
// (dragging moves the window, double-click maximises, and hovering the maximise button shows the Windows 11 snap
// layouts) because the widgets answer the non-client hit test.
#include "ui/Widget.h"

namespace cr {

class CaptionButton : public Widget {
public:
    enum class Kind : std::uint8_t { Minimize, Maximize, Close };
    using enum Kind;
    explicit CaptionButton(Kind k);
    void paint(Painter& p) override;
    void hover(bool on) override;
    bool pointer(const PointerEvent& e) override;
    int ncHit(Point) override;
    void press(bool down);
    void activate();

private:
    Kind m_kind;
    AnimatedFloat m_hover{0};
    bool m_pressed = false;
};

class CaptionBar : public Widget {
public:
    explicit CaptionBar(std::wstring title);
    Size measure(Size avail) override;
    void arrange(Rect r) override;
    void paint(Painter& p) override;
    int ncHit(Point) override;  // empty bar area: HTCAPTION (drag / double-click)
    void setTitle(std::wstring t);
    void setCenter(const std::shared_ptr<Widget>& w) {
        m_center = w;
        add(w);
    }
    void setBack(const std::shared_ptr<Widget>& w) {
        m_back = w;
        add(w);
    }
    static constexpr float kHeight = 36;

private:
    std::wstring m_title;
    std::shared_ptr<CaptionButton> m_min, m_max, m_close;
    std::shared_ptr<Widget> m_center, m_back;
};

}  // namespace cr
