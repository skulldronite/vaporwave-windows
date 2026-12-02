#include "core/App.h"
#include "ui/Cards.h"
#include "ui/DetailHeader.h"
#include "ui/EmptyState.h"
#include "ui/Spotlights.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <utility>

namespace cr {
namespace {
class SpotlightPage : public Page {
public:
    SpotlightPage(SpotlightKind kind, std::function<void()> back) : m_kind(kind) {
        a11y.name = SpotlightTitle(kind);
        auto const head = MakeDetailHeader();
        auto const backButton =
            std::make_shared<IconButton>(L"\xE72B", 18.0f, 40.0f, std::move(back), false, L"Segoe Fluent Icons");
        backButton->a11y.name = L"Back";
        backButton->tooltip = L"Back";
        head->add(backButton);
        m_artwork = MakeSpotlightArtwork(kind);
        head->add(m_artwork);
        auto const text = std::make_shared<Stack>(true);
        text->flex = 1;
        text->spacing = 4;
        text->centerMain = true;
        TextStyle label;
        label.size = 12;
        label.tracking = 1.68f;
        label.weight = 700;
        label.trim = false;
        static const wchar_t* kinds[] = {L"RECENTLY ADDED", L"MOST PLAYED", L"RECENTLY PLAYED"};
        auto const category = std::make_shared<Label>(kinds[static_cast<size_t>(kind)], label);
        category->accent = true;
        text->add(category);
        TextStyle title;
        title.size = 38;
        title.trim = false;
        title.maxLines = 2;
        title.weight = 750;
        text->add(std::make_shared<Label>(SpotlightTitle(kind), title));
        TextStyle meta;
        meta.size = 14;
        meta.trim = false;
        m_meta = std::make_shared<Label>(L"", meta, true);
        text->add(m_meta);
        head->add(text);
        auto const actions = MakeDetailActions();
        m_play = std::make_shared<Button>(L"Play", [this] { play(false); }, true);
        m_play->a11y.name = L"Play all";
        m_shuffle = std::make_shared<Button>(L"Shuffle", [this] { play(true); }, false);
        m_shuffle->setDice(true);
        actions->add(m_play);
        actions->add(m_shuffle);
        head->add(actions);
        add(head);
        m_list = std::make_shared<TrackList>();
        m_list->a11y.name = SpotlightTitle(kind);
        add(m_list);
        m_empty = std::make_shared<EmptyState>(SpotlightGlyph(kind), L"Nothing here yet",
                                               kind == SpotlightKind::RecentlyAdded
                                                   ? L"Add some music to your library first."
                                                   : L"Play some songs and they will show up here.");
        add(m_empty);
        rebuild(false);
    }
    void shown() override { tick(); }
    void tick() override {
        if (m_seenLibrary != Ctl().libSerial || m_seenUser != Ctl().userSerial) {
            rebuild(true);
        } else if (m_seenTrack != Ctl().trackSerial) {
            m_seenTrack = Ctl().trackSerial;
            m_list->rebind();
        }
    }

private:
    void play(bool shuffle) const {
        auto const tracks = SpotlightTracks(m_kind);
        if (tracks.empty()) return;
        if (shuffle)
            Ctl().shuffleIndices(tracks);
        else
            Ctl().playIndices(tracks, 0);
    }
    void rebuild(bool keepScroll) {
        auto const tracks = SpotlightTracks(m_kind);
        double duration = 0;
        if (Ctl().snap)
            for (int const index : tracks)
                duration += Ctl().snap->tracks[static_cast<size_t>(index)].durationSec;
        std::string count = std::to_string(tracks.size()) + (tracks.size() == 1 ? " song" : " songs");
        if (duration > 0) count += "  -  " + vw::FormatTotalDuration(duration);
        m_meta->setText(Wide(count));
        UpdateSpotlightArtwork(*m_artwork, tracks);
        m_list->setIndices(tracks, keepScroll);
        SetPageSectionVisible(*m_list, !tracks.empty());
        SetPageSectionVisible(*m_empty, tracks.empty());
        m_play->setEnabled(!tracks.empty());
        m_shuffle->setEnabled(!tracks.empty());
        m_seenLibrary = Ctl().libSerial;
        m_seenUser = Ctl().userSerial;
        m_seenTrack = Ctl().trackSerial;
        invalidateLayout();
    }
    SpotlightKind m_kind;
    std::shared_ptr<Widget> m_artwork;
    std::shared_ptr<Label> m_meta;
    std::shared_ptr<Button> m_play, m_shuffle;
    std::shared_ptr<TrackList> m_list;
    std::shared_ptr<EmptyState> m_empty;
    uint64_t m_seenLibrary = 0, m_seenUser = 0, m_seenTrack = 0;
};
}  // namespace
std::shared_ptr<Page> MakeSpotlightPage(SpotlightKind kind, std::function<void()> back) {
    return std::make_shared<SpotlightPage>(kind, std::move(back));
}
}  // namespace cr
