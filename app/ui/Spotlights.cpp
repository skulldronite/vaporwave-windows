#include "ui/Spotlights.h"

#include "core/App.h"
#include "ui/Cards.h"
#include "ui/Icons.h"
#include "ui/Panels.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace cr {
const wchar_t* SpotlightTitle(SpotlightKind kind) {
    static const wchar_t* titles[] = {L"Recently added", L"Most played", L"Recently played"};
    return titles[static_cast<size_t>(kind)];
}
const wchar_t* SpotlightGlyph(SpotlightKind kind) {
    static const wchar_t* glyphs[] = {icon::Recent, icon::Trending, icon::Music};
    return glyphs[static_cast<size_t>(kind)];
}
std::vector<int> SpotlightTracks(SpotlightKind kind) {
    auto const snapshot = Ctl().snap;
    if (!snapshot) return {};
    switch (kind) {
    case SpotlightKind::RecentlyAdded:
        return vw::RecentlyAddedTracks(*snapshot);
    case SpotlightKind::MostPlayed:
        return vw::MostPlayedTracks(*snapshot, Ctl().user);
    case SpotlightKind::RecentlyPlayed:
        return vw::RecentlyPlayedTracks(*snapshot, Ctl().user);
    }
    return {};
}
namespace {
class SpotlightArtwork : public ClickPanel {
public:
    SpotlightArtwork(SpotlightKind kind, bool hero) : m_kind(kind), m_hero(hero) {
        width = height = hero ? 148.0f : 72.0f;
        focusable = hero && kind == SpotlightKind::MostPlayed;
        a11y.role = focusable ? Role::Button : Role::Image;
        a11y.name = focusable ? L"Play most played" : SpotlightTitle(kind);
        m_image = std::make_shared<ImageView>(hero ? 16.0f : 12.0f);
        m_placeholder = IconGlyph(SpotlightGlyph(kind), hero ? 52.0f : 26.0f);
        m_placeholder->style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        add(m_image);
        add(m_placeholder);
    }
    void update(const std::vector<int>& tracks) {
        m_request.reset();
        m_image->setBitmap(nullptr);
        m_placeholder->visible = true;
        bool const active = m_hero && m_kind == SpotlightKind::MostPlayed && !tracks.empty();
        if (!active && H()->focus() == this) H()->setFocus(nullptr);
        focusable = active;
        a11y.role = active ? Role::Button : Role::Image;
        a11y.name = active ? L"Play most played" : SpotlightTitle(m_kind);
        onClick = active ? std::function<void()>{[kind = m_kind] {
            auto const current = SpotlightTracks(kind);
            if (!current.empty()) Ctl().playIndices(current, 0);
        }}
                         : std::function<void()>{};
        m_pulse = active;
        if (!Ctl().snap || tracks.empty()) return;
        ItemData data;
        FillCover(data, Ctl().snap->tracks[static_cast<size_t>(tracks.front())], m_hero ? 320 : 128);
        if (data.imageKey.empty()) return;
        if (auto const bitmap = H()->images().peek(data.imageKey)) {
            m_image->setBitmap(bitmap);
            m_placeholder->visible = false;
        } else {
            m_request = std::make_shared<const std::string>(data.imageKey);
            std::weak_ptr<const std::string> const request = m_request;
            std::weak_ptr<ImageView> const image = m_image;
            std::weak_ptr<Label> const placeholder = m_placeholder;
            H()->images().request(data.imageKey, data.imageLoader, [request, image, placeholder] {
                auto const key = request.lock();
                auto const view = image.lock();
                auto const glyph = placeholder.lock();
                if (!key || !view || !glyph) return;
                auto const bitmap = H()->images().peek(*key);
                view->setBitmap(bitmap);
                glyph->visible = bitmap == nullptr;
                Widget::invalidate();
            });
        }
    }
    void arrange(Rect rect) override {
        m_bounds = rect;
        m_image->arrange(localBounds());
        float const size = m_hero ? 64.0f : 40.0f;
        float const glyphHeight = m_placeholder->desired(Size{.w = size, .h = rect.h}).h;
        m_placeholder->arrange(
            Rect{.x = (rect.w - size) / 2, .y = (rect.h - glyphHeight) / 2, .w = size, .h = glyphHeight});
    }
    bool pointer(const PointerEvent& event) override { return onClick && ClickPanel::pointer(event); }
    bool key(const KeyEvent& event) override { return onClick && ClickPanel::key(event); }
    bool invokable() const override { return static_cast<bool>(onClick); }
    void hover(bool on) override {
        m_hover = on;
        ClickPanel::hover(on && (!m_hero || static_cast<bool>(onClick)));
    }
    void paint(Painter& painter) override {
        painter.save();
        painter.pushClip(localBounds());
        if (m_pulse) {
            float const scale = 1.0f + 0.011f * (1.0f - std::cos(static_cast<float>(std::fmod(FrameTimeMs(), 2600.0) /
                                                                                    2600.0 * 6.283185307179586)));
            painter.scale(scale, scale, m_bounds.w / 2, m_bounds.h / 2);
            H()->requestFrame();
        }
        paintChildren(painter);
        painter.popClip();
        painter.restore();
        if (onClick && m_hover) {
            painter.fillRound(localBounds(), 16, Color{.r = 0, .g = 0, .b = 0, .a = 0.22f});
            Point const center{.x = m_bounds.w / 2, .y = m_bounds.h / 2};
            painter.fillEllipse(center, 24, 24, Color{.r = 0, .g = 0, .b = 0, .a = 0.55f});
            painter.fillPolygon({Point{.x = center.x - 5, .y = center.y - 9}, Point{.x = center.x + 10, .y = center.y},
                                 Point{.x = center.x - 5, .y = center.y + 9}},
                                Color{.r = 1, .g = 1, .b = 1, .a = 1});
        }
        if (focusable && H()->focus() == this && H()->focusVisible())
            painter.strokeRound(localBounds(), 16, 2, Pal().primary);
    }

private:
    SpotlightKind m_kind;
    bool m_hero, m_pulse = false, m_hover = false;
    std::shared_ptr<ImageView> m_image;
    std::shared_ptr<Label> m_placeholder;
    std::shared_ptr<const std::string> m_request;
};
class SpotlightTile : public ClickPanel {
public:
    explicit SpotlightTile(SpotlightKind kind) : m_kind(kind) {
        height = 96;
        padding = Insets(12);
        spacing = 14;
        cross = Align::Center;
        m_art = std::make_shared<SpotlightArtwork>(kind, false);
        add(m_art);
        auto const text = std::make_shared<Stack>(true);
        text->flex = 1;
        text->cross = Align::Stretch;
        text->spacing = 2;
        TextStyle title;
        title.size = 15.5f;
        title.weight = 650;
        text->add(std::make_shared<Label>(SpotlightTitle(kind), title));
        m_count = DimLabel(L"", 12.5f, 400);
        text->add(m_count);
        add(text);
        onClick = [kind] {
            OpenDetail(Detail{.kind = Detail::Spotlight, .key = "", .id = static_cast<uint64_t>(kind)});
        };
        refresh();
    }
    void paint(Painter& painter) override {
        ClickPanel::paint(painter);
        if (H()->focus() == this && H()->focusVisible()) painter.strokeRound(localBounds(), radius, 2, Pal().primary);
    }
    void refresh() {
        auto const tracks = SpotlightTracks(m_kind);
        std::wstring const count = tracks.empty()
                                       ? L"Nothing yet"
                                       : std::to_wstring(tracks.size()) + (tracks.size() == 1 ? L" song" : L" songs");
        m_count->setText(count);
        a11y.name = std::wstring(SpotlightTitle(m_kind)) + L", " + count;
        m_art->update(tracks);
    }

private:
    SpotlightKind m_kind;
    std::shared_ptr<SpotlightArtwork> m_art;
    std::shared_ptr<Label> m_count;
};
class SpotlightTiles : public Widget {
public:
    SpotlightTiles() {
        a11y.role = Role::Pane;
        a11y.name = L"Spotlight";
        for (auto const kind : {SpotlightKind::RecentlyAdded, SpotlightKind::MostPlayed, SpotlightKind::RecentlyPlayed})
            add(std::make_shared<SpotlightTile>(kind));
    }
    void refresh() {
        for (auto const& child : m_kids)
            dynamic_cast<SpotlightTile&>(*child).refresh();
    }
    Size measure(Size avail) override {
        int const columns = columnCount(avail.w);
        int const rows = (3 + columns - 1) / columns;
        return Size{.w = avail.w, .h = static_cast<float>(rows) * 108 - 12};
    }
    void arrange(Rect rect) override {
        m_bounds = rect;
        int const columns = columnCount(rect.w);
        float const cell = (rect.w - static_cast<float>(columns - 1) * 12) / static_cast<float>(columns);
        for (int i = 0; i < 3; ++i) {
            int const column = i % columns;
            int const row = i / columns;
            m_kids[static_cast<size_t>(i)]->arrange(Rect{
                .x = static_cast<float>(column) * (cell + 12), .y = static_cast<float>(row) * 108, .w = cell, .h = 96});
        }
    }

private:
    static int columnCount(float width) { return std::clamp(static_cast<int>((width + 12) / 242), 1, 3); }
};
}  // namespace
std::shared_ptr<Widget> MakeSpotlightTiles() {
    return std::make_shared<SpotlightTiles>();
}
void RefreshSpotlightTiles(Widget& tiles) {
    dynamic_cast<SpotlightTiles&>(tiles).refresh();
}
std::shared_ptr<Widget> MakeSpotlightArtwork(SpotlightKind kind) {
    return std::make_shared<SpotlightArtwork>(kind, true);
}
void UpdateSpotlightArtwork(Widget& artwork, const std::vector<int>& tracks) {
    dynamic_cast<SpotlightArtwork&>(artwork).update(tracks);
}
}  // namespace cr
