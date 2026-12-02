#include "ui/TrackList.h"

#include "core/App.h"
#include "ui/MatIcons.h"
#include "ui/TrackSections.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>

namespace cr {

// ------------------------------------------------------------------------------------------------ the list
TrackList::TrackList(bool album, std::shared_ptr<Widget> leading) : m_album(album) {
    flex = 1;
    m_items = std::make_shared<VirtualItems>();
    m_items->itemHeight = 56;
    m_items->gapY = 2;
    m_items->padding = Insets(16, 4, 8, 20);
    if (m_album) {
        albumColumn = false;
        m_items->create = [] { return std::make_shared<AlbumListRow>(); };
        m_items->bind = [this](Widget& w, int i) {
            auto& row = dynamic_cast<AlbumListRow&>(w);
            auto const& entry = m_albumRows[static_cast<size_t>(i)];
            row.setEntry(entry);
            if (entry.position >= 0) bindRow(row.track(), entry.position);
        };
    } else {
        m_items->create = [] { return std::make_shared<TrackRow>(); };
        m_items->bind = [this](Widget& w, int i) { bindRow(dynamic_cast<TrackRow&>(w), i); };
    }
    if (leading) {
        setContent(MakeTrackSections(std::move(leading), m_items));
        a11y.role = Role::Pane;
        m_items->a11y.role = Role::List;
        m_items->a11y.name = L"All songs";
    } else {
        setContent(m_items);
        a11y.role = Role::List;
    }
    a11y.name = L"Tracks";
    bubbleText = [this](float offset) -> std::wstring {
        if (m_album || m_idx.empty() || !bubbleFor) return L"";
        float const leadingHeight = m_items->parent() == this ? 0.0f : m_items->bounds().y;
        int const pos =
            std::clamp(static_cast<int>((offset - leadingHeight - 4) / 58.0f), 0, static_cast<int>(m_idx.size()) - 1);
        return bubbleFor(pos);
    };
}

void TrackList::setIndices(std::vector<int> idx, bool keepScroll, std::vector<size_t> playlistPositions) {
    float const off = offset();
    m_idx = std::move(idx);
    m_playlistPositions = std::move(playlistPositions);
    m_albumRows = m_album && Ctl().snap ? BuildAlbumRows(*Ctl().snap, m_idx) : std::vector<AlbumRowEntry>{};
    m_items->setCount(static_cast<int>(m_album ? m_albumRows.size() : m_idx.size()));
    scrollTo(keepScroll ? off : 0, false);
}

void TrackList::rebind() {
    m_items->rebind();
}

void TrackList::bindRow(TrackRow& row, int pos) {
    if (!Ctl().snap || pos < 0 || std::cmp_greater_equal(pos, m_idx.size())) return;
    const vw::Track& t = Ctl().snap->tracks[static_cast<size_t>(m_idx[static_cast<size_t>(pos)])];
    ItemData d;
    d.title = Wide(t.title);
    d.subtitle = Wide(t.artist);
    d.extra = Wide(t.album);
    d.duration = Wide(vw::FormatDuration(t.durationSec));
    if (!m_album) FillCover(d, t, 96);
    row.setData(d, false);
    row.albumColumn = albumColumn;
    row.setHighlight(pos == highlightRow);
    row.setCurrent(IsCurrent(t.id));
    vw::TrackId const id = t.id;
    row.setHeart(showHeart, Ctl().user.isFavourite(id), ringStart ? ringStart(id) : 0.0);
    row.onClick = [this, pos] {
        if (onPlay)
            onPlay(pos);
        else
            Ctl().playIndices(m_idx, pos);
    };
    row.onHeart = [this, id] {
        if (onHeart) onHeart(id);
    };
    std::optional<size_t> playlistPosition;
    if (std::cmp_less(pos, m_playlistPositions.size()))
        playlistPosition = m_playlistPositions[static_cast<size_t>(pos)];
    row.onContext = [id, pid = playlistId, playlistPosition, hideGoTo = hideGoTo](Point at) {
        ShowTrackMenu(id, at, pid, playlistPosition, hideGoTo);
    };
}

}  // namespace cr
