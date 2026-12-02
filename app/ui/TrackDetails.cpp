#include "ui/TrackDetails.h"

#include "ui/Clipboard.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/SelectableText.h"
#include "ui/TrackActions.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {
namespace {
class TrackDetails : public Widget {
public:
    explicit TrackDetails(const vw::Track& track) {
        a11y.role = Role::Pane;
        a11y.name = vw::Widen(track.title);
        TextStyle title;
        title.size = 20;
        title.weight = 700;
        m_title = std::make_shared<Label>(vw::Widen(track.title), title);
        add(m_title);
        m_content = std::make_shared<Stack>(true);
        m_content->cross = Align::Stretch;
        m_content->spacing = 10;
        m_scroll = std::make_shared<ScrollView>();
        m_scroll->setContent(m_content);
        m_scroll->a11y.role = Role::Pane;
        m_scroll->a11y.name = L"Track information";
        add(m_scroll);
        row(L"Artist", track.artist);
        row(L"Album", track.album);
        row(L"Genre", track.genreRaw);
        row(L"Year", track.year != 0 ? std::to_string(track.year) : "");
        std::string position;
        if (track.trackNo != 0) position = "Track " + std::to_string(track.trackNo);
        if (track.discNo != 0)
            position += (position.empty() ? "" : "  -  ") + std::string("Disc ") + std::to_string(track.discNo);
        row(L"Position", position);
        row(L"Length", vw::FormatDuration(track.durationSec));
        row(L"Format", vw::TechnicalDetails(track));
        std::string channels;
        if (track.channels == 1)
            channels = "Mono";
        else if (track.channels == 2)
            channels = "Stereo";
        else if (track.channels > 0)
            channels = std::to_string(track.channels) + " channels";
        row(L"Channels", channels);
        row(L"Size", vw::FormatFileSize(track.sizeBytes));
        row(L"Lyrics", track.hasLyrics ? "Embedded" : "");
        row(L"Path", track.path);
        m_buttons = std::make_shared<Stack>(false);
        m_buttons->spacing = 8;
        m_buttons->add(std::make_shared<Button>(
            L"Copy path",
            [path = vw::Widen(track.path)] {
                H()->closePopups();
                H()->showToast(CopyTextToClipboard(path) ? L"Path copied" : L"Could not copy path");
            },
            true));
        m_buttons->add(std::make_shared<Button>(L"Show in Explorer", [path = track.path] {
            H()->closePopups();
            ShowTrackInExplorer(path);
        }));
        m_buttons->add(std::make_shared<Button>(L"Close", [] { H()->closePopups(); }));
        add(m_buttons);
    }
    Size measure(Size avail) override {
        float const dialogWidth = std::min(520.0f, avail.w - 32);
        Size const content = m_content->desired(Size{.w = dialogWidth - 60, .h = 1e6f});
        return Size{.w = dialogWidth, .h = std::min(148 + std::min(460.0f, content.h), avail.h - 32)};
    }
    void arrange(Rect r) override {
        m_bounds = r;
        m_title->arrange(Rect{.x = 24, .y = 20, .w = r.w - 48, .h = 28});
        m_scroll->arrange(Rect{.x = 24, .y = 62, .w = r.w - 48, .h = std::max(1.0f, r.h - 148)});
        Size const buttons = m_buttons->desired(Size{.w = r.w - 48, .h = 40});
        m_buttons->arrange(Rect{.x = r.w - 24 - buttons.w, .y = r.h - 60, .w = buttons.w, .h = 40});
    }
    void paint(Painter& p) override {
        p.fillRound(localBounds(), 22, Pal().container);
        p.strokeRound(localBounds(), 22, 1, WithAlpha(Pal().outlineVar, 0.8f));
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }

private:
    void row(const wchar_t* label, const std::string& value) {
        if (value.empty()) return;
        auto const pair = std::make_shared<Stack>(true);
        pair->cross = Align::Stretch;
        pair->spacing = 1;
        TextStyle caption;
        caption.size = 12;
        pair->add(std::make_shared<Label>(label, caption, true));
        auto const text = std::make_shared<SelectableText>(vw::Widen(value));
        std::weak_ptr<SelectableText> const weak = text;
        text->onFocus = [this, weak] {
            if (auto const target = weak.lock()) {
                float const top = target->toWindow(Point{}).y - m_scroll->toWindow(Point{}).y;
                if (top < 0)
                    m_scroll->scrollTo(m_scroll->offset() + top, false);
                else if (top + target->bounds().h > m_scroll->bounds().h)
                    m_scroll->scrollTo(m_scroll->offset() + top + target->bounds().h - m_scroll->bounds().h, false);
            }
        };
        pair->add(text);
        m_content->add(pair);
    }
    std::shared_ptr<Label> m_title;
    std::shared_ptr<Stack> m_content, m_buttons;
    std::shared_ptr<ScrollView> m_scroll;
};
}  // namespace
void ShowTrackDetails(const vw::Track& track) {
    H()->showPopup(std::make_shared<TrackDetails>(track), Point{.x = -1, .y = -1}, true);
}
}  // namespace cr
