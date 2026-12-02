#include "ui/Panels.h"

#include "core/Anim.h"
#include "core/App.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cr {

// ------------------------------------------------------------------------------------------------ panels
void Panel::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect const r = localBounds();
    Color c = pal.primaryFaint;
    if (level == Container)
        c = pal.high;
    else if (level == High)
        c = pal.highest;
    p.fillRound(r, radius, c);
    if (outline) p.strokeRound(r, radius, 1, pal.primarySoft);
    paintChildren(p);
}
void ClickPanel::paint(Painter& p) {
    const Palette& pal = Pal();
    Rect const r = localBounds();
    float const hv = m_hover.value();
    p.fillRound(r, radius, Mix(pal.high, pal.highest, hv));
    paintChildren(p);
}
bool ClickPanel::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Down && e.button == 1) return true;
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
        if (onClick) onClick();
        return true;
    }
    return false;
}
void ClickPanel::hover(bool on) {
    m_hover.animateTo(on ? 1.0f : 0.0f, 120);
    H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    invalidate();
}
bool ClickPanel::key(const KeyEvent& e) {
    if (e.vk == VK_RETURN || e.vk == VK_SPACE) {
        if (onClick) onClick();
        return true;
    }
    return false;
}

// ------------------------------------------------------------------------------------------------ small pieces
std::shared_ptr<Label> IconGlyph(const wchar_t* glyph, float size, bool accent) {
    TextStyle s;
    s.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    s.size = size;
    s.trim = false;
    auto l = std::make_shared<Label>(glyph, s, !accent);
    l->accent = accent;
    l->a11y.role = Role::None;
    l->a11y.name.clear();
    return l;
}
std::shared_ptr<Label> DimLabel(const std::wstring& text, float size, int weight) {
    TextStyle s;
    s.size = size;
    s.weight = weight;
    s.trim = false;
    return std::make_shared<Label>(text, s, true);
}
std::shared_ptr<Stack> SectionHead(const wchar_t* glyph, const std::wstring& title,
                                   const std::shared_ptr<Widget>& right) {
    auto row = std::make_shared<Stack>(false);
    row->cross = Align::Center;
    row->spacing = 12;
    row->add(IconGlyph(glyph, 18));
    TextStyle t;
    t.size = 17;
    t.weight = 700;
    t.trim = false;
    auto const l = std::make_shared<Label>(title, t);
    l->flex = 1;
    row->add(l);
    if (right) row->add(right);
    return row;
}
std::shared_ptr<Stack> SwitchRow(const std::wstring& title, const std::wstring& desc, bool on,
                                 std::function<void(bool)> onChange, std::shared_ptr<Switch>* out) {
    auto row = std::make_shared<Stack>(false);
    row->cross = Align::Center;
    row->spacing = 16;
    auto const texts = std::make_shared<Stack>(true);
    texts->flex = 1;
    texts->spacing = 2;
    TextStyle t;
    t.size = 14.5f;
    t.weight = 600;
    t.trim = false;
    TextStyle d;
    d.size = 12.5f;
    d.trim = false;
    texts->add(std::make_shared<Label>(title, t));
    texts->add(std::make_shared<Label>(desc, d, true));
    row->add(texts);
    auto sw = std::make_shared<Switch>(on);
    sw->a11y.name = title;
    sw->onChange = std::move(onChange);
    row->add(sw);
    if (out != nullptr) *out = std::move(sw);
    return row;
}

Pills::Pills(const std::vector<std::wstring>& names, const std::function<void(int)>& onPick) : Stack(false) {
    spacing = 8;
    cross = Align::Center;
    for (size_t i = 0; i < names.size(); ++i) {
        int const idx = static_cast<int>(i);
        auto const b = std::make_shared<Button>(
            names[i],
            [this, idx, onPick] {
                select(idx);
                if (onPick) onPick(idx);
            },
            false);
        add(b);
        m_btns.push_back(b);
    }
}
void Pills::select(int i) {
    m_sel = i;
    for (size_t k = 0; k < m_btns.size(); ++k)
        m_btns[k]->setFilled(std::cmp_equal(k, i));
}

// ------------------------------------------------------------------------------------------------ slider row
SliderRow::SliderRow(const wchar_t* glyph, const std::wstring& label, double lo, double hi, double step, double def,
                     std::function<std::wstring(double)> fmt, std::function<void(double)> onChange)
    : Stack(true), m_lo(lo), m_hi(hi), m_step(step), m_def(def), m_x(def), m_fmt(std::move(fmt)),
      m_onChange(std::move(onChange)) {
    spacing = 6;
    cross = Align::Stretch;
    auto const head = std::make_shared<Stack>(false);
    head->cross = Align::Center;
    head->spacing = 10;
    head->add(IconGlyph(glyph, 16));
    TextStyle t;
    t.size = 14.5f;
    t.weight = 600;
    auto const l = std::make_shared<Label>(label, t);
    l->flex = 1;
    head->add(l);
    m_reset = std::make_shared<IconButton>(
        L"\xE72C", 12.0f, 30.0f,
        [this] {
            set(m_def);
            if (m_onChange) m_onChange(m_def);
        },
        false, L"Segoe Fluent Icons");
    m_reset->a11y.name = L"Reset " + label;
    m_reset->tooltip = L"Reset";
    head->add(m_reset);
    TextStyle v;
    v.size = 14;
    v.weight = 700;
    v.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
    m_value = std::make_shared<Label>(L"", v);
    m_value->accent = true;
    m_value->width = 64;
    head->add(m_value);
    add(head);
    m_slider = std::make_shared<Slider>();
    m_slider->alwaysShowThumb = true;
    m_slider->height = 24;
    m_slider->a11y.name = label;
    m_slider->onChange = [this](float v, bool final) {
        double x = m_lo + v * (m_hi - m_lo);
        if (m_step > 0) x = m_lo + std::round((x - m_lo) / m_step) * m_step;
        changed(std::clamp(x, m_lo, m_hi), true);
        (void) final;
    };
    add(m_slider);
    set(def);
}
void SliderRow::changed(double x, bool fromUser) {
    m_x = x;
    m_value->setText(m_fmt(x));
    bool const off = std::abs(x - m_def) > m_step * 0.4;
    if (m_reset->visible != off) {
        m_reset->visible = off;
        invalidateLayout();
    }
    m_slider->setValue(static_cast<float>((x - m_lo) / (m_hi - m_lo)));
    if (fromUser && m_onChange) m_onChange(x);
}
void SliderRow::set(double x) {
    changed(std::clamp(x, m_lo, m_hi), false);
}

// ------------------------------------------------------------------------------------------------ colour picker
ColorPicker::ColorPicker() {
    a11y.role = Role::Slider;
    a11y.name = L"Colour";
}
void ColorPicker::paint(Painter& p) {
    float const w = m_bounds.w;
    Rect const sq{.x = 0, .y = 0, .w = w, .h = kSquare};
    Color const hc = FromHsv(hue, 1, 1);
    p.fillRound(sq, 12, hc);
    p.gradient(sq, 12,
               {{.position = 0.0f, .color = Color{.r = 1, .g = 1, .b = 1, .a = 1}},
                {.position = 1.0f, .color = Color{.r = 1, .g = 1, .b = 1, .a = 0}}},
               Point{.x = 0, .y = 0}, Point{.x = 1, .y = 0});
    p.gradient(sq, 12,
               {{.position = 0.0f, .color = Color{.r = 0, .g = 0, .b = 0, .a = 0}},
                {.position = 1.0f, .color = Color{.r = 0, .g = 0, .b = 0, .a = 1}}},
               Point{.x = 0, .y = 0}, Point{.x = 0, .y = 1});
    Point const tp{.x = std::clamp(sat * w, 11.0f, w - 11), .y = std::clamp((1 - val) * kSquare, 11.0f, kSquare - 11)};
    p.fillEllipse(tp, 11, 11, Color{.r = 1, .g = 1, .b = 1, .a = 1});
    p.fillEllipse(tp, 8, 8, FromHsv(hue, sat, val));
    float const sy = kSquare + 12;
    Rect const strip{.x = 0, .y = sy + (kStrip - 14) / 2, .w = w, .h = 14};
    std::vector<GradientStop> stops;
    stops.reserve(7);
    for (int i = 0; i <= 6; ++i) {
        const auto step = static_cast<float>(i);
        stops.push_back(GradientStop{.position = step / 6.0f, .color = FromHsv(step * 60.0f, 0.65f, 0.95f)});
    }
    p.gradient(strip, 7, stops, Point{.x = 0, .y = 0}, Point{.x = 1, .y = 0});
    float const x = 13 + (w - 26) * (hue / 359.0f);
    p.fillEllipse(Point{.x = x, .y = sy + kStrip / 2}, 13, 13, Color{.r = 1, .g = 1, .b = 1, .a = 1});
    p.fillEllipse(Point{.x = x, .y = sy + kStrip / 2}, 10, 10, FromHsv(hue, 0.65f, 0.85f));
}
void ColorPicker::drag(Point pos, bool final) {
    float const w = std::max(1.0f, m_bounds.w);
    if (m_mode == 1) {
        sat = std::clamp(pos.x / w, 0.0f, 1.0f);
        val = 1 - std::clamp(pos.y / kSquare, 0.0f, 1.0f);
    } else if (m_mode == 2) {
        hue = std::clamp((pos.x - 13) / std::max(1.0f, w - 26), 0.0f, 1.0f) * 359.0f;
    }
    invalidate();
    if (onChange) onChange(hue, sat, val, final);
}
bool ColorPicker::pointer(const PointerEvent& e) {
    if (e.type == PointerEvent::Down && e.button == 1) {
        m_mode = e.pos.y < kSquare + 6 ? 1 : 2;
        H()->capture(this);
        drag(e.pos, false);
        return true;
    }
    if (e.type == PointerEvent::Move && (m_mode != 0)) {
        drag(e.pos, false);
        return true;
    }
    if (e.type == PointerEvent::Up && e.button == 1 && (m_mode != 0)) {
        drag(e.pos, true);
        m_mode = 0;
        H()->capture(nullptr);
        return true;
    }
    return false;
}

ColorDot::ColorDot(Color c, float size, std::function<void()> click) : onClick(std::move(click)), m_c(c), m_size(size) {
    if (onClick) {
        focusable = true;
        a11y.role = Role::Button;
    }
}
void ColorDot::paint(Painter& p) {
    float const r = m_size / 2;
    p.fillEllipse(Point{.x = r, .y = r}, r, r, Pal().outlineVar);
    p.fillEllipse(Point{.x = r, .y = r}, r - 1.5f, r - 1.5f, m_c);
}
bool ColorDot::pointer(const PointerEvent& e) {
    if (!onClick) return false;
    if (e.type == PointerEvent::Down && e.button == 1) return true;
    if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
        onClick();
        return true;
    }
    return false;
}

// ------------------------------------------------------------------------------------------------ spectrum
void Spectrum::paint(Painter& p) {
    double const now = FrameTimeMs();
    float const dt = m_last > 0 ? static_cast<float>(std::clamp((now - m_last) / 1000.0, 0.0, 0.1)) : 0.016f;
    m_last = now;
    float spec[kBars];
    bool const playing = HasCtl() && Ctl().audio.playing();
    if (HasCtl())
        Ctl().audio.spectrum(spec, kBars);
    else
        std::fill(spec, spec + kBars, 0.0f);
    const Palette& pal = Pal();
    const float W = m_bounds.w, Ht = m_bounds.h, slot = W / kBars, bw = std::max(1.0f, slot - 4);
    bool moving = false;
    for (int i = 0; i < kBars; ++i) {
        float const target = playing ? std::clamp(spec[i], 0.0f, 1.0f) : 0.0f;
        float const tau = target > m_level[i] ? 0.03f : 0.12f;
        m_level[i] += (target - m_level[i]) * (1 - std::exp(-dt / tau));
        if (std::abs(target - m_level[i]) < 0.003f)
            m_level[i] = target;
        else
            moving = true;
        float const lv = m_level[i];
        float const bh = std::max(4.0f, (Ht - 4) * (0.04f + 0.96f * lv));
        Color const c = Mix(pal.primary, pal.secondary, static_cast<float>(i) / static_cast<float>(kBars - 1));
        p.fillRound(Rect{.x = slot * static_cast<float>(i) + 2, .y = Ht - bh, .w = bw, .h = bh}, 3,
                    WithAlpha(c, 0.9f * (0.45f + 0.55f * lv)));
    }
    if (moving || playing)
        invalidate();
    else
        m_last = 0;
}

float WrapRow::flow(float w, bool place) {
    float x = 0, y = 0, lineH = 0;
    for (auto const& k : m_kids) {
        if (!k->visible) continue;
        Size const d = k->desired(Size{.w = w, .h = 1e6f});
        if (x > 0 && x + d.w > w) {
            x = 0;
            y += lineH + vGap;
            lineH = 0;
        }
        if (place) k->arrange(Rect{.x = x, .y = y, .w = d.w, .h = d.h});
        x += d.w + hGap;
        lineH = std::max(lineH, d.h);
    }
    return y + lineH;
}

// ------------------------------------------------------------------------------------------------ fold grid
float FoldGrid::layoutFor(float w, bool place) {
    bool const two = w >= minTwoColumn;
    float const colW = two ? (w - gap) / 2 : std::min(w, singleMax);
    float y[2] = {0, 0};
    float total = 0;
    float const ox = (w - (two ? w : colW)) / 2;  // the block sits in the middle while it is narrower than the page
    for (size_t i = 0; i < m_kids.size(); ++i) {
        Widget* k = m_kids[i].get();
        if (!k->visible) continue;
        bool const full = two && i < m_span.size() && m_span[i];
        float const cw = full ? w : colW;
        Size const d = k->desired(Size{.w = cw, .h = 1e6f});
        if (full) {
            float const top = std::max(y[0], y[1]);
            if (place) k->arrange(Rect{.x = ox, .y = top, .w = two ? w : colW, .h = d.h});
            y[0] = y[1] = top + d.h + gap;
        } else {
            int const preferred = i < m_columns.size() ? m_columns[i] : -1;
            int c = 0;
            if (two) {
                c = y[0] > y[1] ? 1 : 0;
                if (preferred >= 0) c = std::clamp(preferred, 0, 1);
            }
            if (place) k->arrange(Rect{.x = ox + (c == 0 ? 0.0f : colW + gap), .y = y[c], .w = colW, .h = d.h});
            y[c] += d.h + gap;
        }
        total = std::max(y[0], y[1]);
    }
    return std::max(0.0f, total - gap);
}

// ------------------------------------------------------------------------------------------------ page frame
ColumnPage::ColumnPage(const std::wstring& title, const std::wstring& subtitle, float maxWidth) {
    a11y.name = title;
    auto const head = std::make_shared<Stack>(true);
    head->padding = Insets(0, 22, 0, 4);
    head->spacing = 2;
    TextStyle t;
    t.size = 28;
    t.weight = 700;
    t.trim = false;
    TextStyle s;
    s.size = 13.5f;
    s.trim = false;
    head->add(std::make_shared<Label>(title, t));
    head->add(std::make_shared<Label>(subtitle, s, true));
    column = std::make_shared<Stack>(true);
    column->padding = Insets(28, 0, 28, 36);
    column->spacing = 16;
    column->cross = Align::Stretch;
    column->maxWidth = 1700;
    fold = std::make_shared<FoldGrid>();
    fold->minTwoColumn = 976;  // two columns of at least 480
    fold->singleMax = maxWidth;
    column->add(fold);
    fold->addSection(head, true);  // the title sits in the same centred block as the sections
    scroll = std::make_shared<ScrollView>();
    scroll->flex = 1;
    scroll->setContent(column);
    add(scroll);
}

}  // namespace cr
