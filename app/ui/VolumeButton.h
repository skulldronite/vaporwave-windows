#pragma once
#include "ui/Controls.h"

namespace cr {
class VolumeButton : public IconButton {
public:
    VolumeButton(float iconSize, float box, std::function<void()> click);
    void setLevel(float volume);

protected:
    void paintGlyph(Painter& painter, Rect rect, Color ink) override;

private:
    float m_size;
    int m_level = -1;
    AnimatedFloat m_muted{0};
    AnimatedFloat m_bars[3]{AnimatedFloat{1}, AnimatedFloat{1}, AnimatedFloat{1}};
};
}  // namespace cr
