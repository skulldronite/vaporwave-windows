#pragma once
#include "ui/NowPlaying.h"
#include "core/App.h"
#include "ui/AccentRoles.h"
#include "ui/MatIcons.h"

namespace cr {
// One contextual destination. The content itself identifies the current view.
class PanelDestination : public Button {
 public:
  explicit PanelDestination(std::function<void()> action) : Button(L"", std::move(action)) {
    height = 36;
    width = 156;
    setBack(false);
  }
  void setBack(bool back) {
    m_back = back;
    a11y.name = tooltip = back ? L"Back to queue" : L"Lyrics";
    invalidate();
  }
  void setShown(bool shown, bool animate = true) {
    if (m_shown == shown && animate) return;
    m_shown = shown;
    if (animate) m_presence.animateTo(shown ? 1.0f : 0.0f, 220);
    else m_presence.set(shown ? 1.0f : 0.0f);
    visible = shown || m_presence.moving();
    a11y.exposed = shown;
    invalidate();
  }
  Widget* hitTest(Point point) override { return m_shown ? Button::hitTest(point) : nullptr; }
  void paint(Painter& p) override {
    float const presence = m_presence.value();
    if (presence <= 0) { visible = false; return; }
    p.pushClip({.w = m_bounds.w * presence, .h = m_bounds.h});
    Button::paint(p);
    AccentRoles roles{};
    bool moving = false;
    Color ink = Pal().text;
    if (Ctl().user.settings.artColors && !Pal().highContrast && PlayerArtRoles(roles, moving))
      ink = roles.ink;
    TextStyle icon;
    icon.family = L"Vaporwave Icons";
    icon.size = 18;
    icon.trim = false;
    if (m_back) {
      p.fillRound({.x = 14, .y = 17, .w = 14, .h = 1.6f}, 0.8f, ink);
      p.fillPolygon({{13, 17.8f}, {19, 12.5f}, {19, 23.1f}}, ink);
    } else {
      p.drawText(p.text().layout(mat::Lyrics, icon, 24).Get(), {.x = 12, .y = 9}, ink);
    }
    TextStyle label;
    label.size = 13;
    label.weight = 600;
    p.drawText(p.text().layout(m_back ? L"Back to queue" : L"Lyrics", label, m_bounds.w - 46).Get(),
               {.x = 38, .y = 9}, ink);
    p.popClip();
    if (moving || m_presence.moving()) invalidate();
  }
 private:
  bool m_back = false, m_shown = false;
  AnimatedFloat m_presence{0};
};
}  // namespace cr
