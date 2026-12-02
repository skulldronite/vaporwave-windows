#include "ui/ArtistAlbums.h"

#include "core/App.h"
#include "ui/EmptyState.h"
#include "ui/GroupActions.h"
#include "util/Text.h"

#include <algorithm>
#include <utility>

namespace cr {
ArtistAlbums::ArtistAlbums() {
    a11y.role = Role::Pane;
    a11y.name = L"Artist album sections";
    TextStyle title;
    title.size = 20;
    title.weight = 700;
    m_title = std::make_shared<Label>(L"Albums", title);
    m_allSongs = std::make_shared<Label>(L"All songs", title);
    TextStyle count;
    count.size = 14;
    count.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
    m_count = std::make_shared<Label>(L"", count, true);
    m_grid = std::make_shared<VirtualItems>();
    m_grid->grid = true;
    m_grid->cellWidth = 182;  // A 160-pixel cover plus the card's padding, before leftover width is shared.
    m_grid->gapX = 8;
    m_grid->gapY = 6;
    m_grid->padding = Insets(6, 0, 6, 12);
    m_grid->cellHeight = [](float cellWidth) { return cellWidth + 50; };
    m_grid->a11y.role = Role::List;
    m_grid->a11y.name = L"Artist albums";
    m_grid->create = [] { return std::make_shared<CoverCard>(); };
    m_grid->bind = [this](Widget& widget, int index) {
        auto& card = dynamic_cast<CoverCard&>(widget);
        auto const& album = m_albums[static_cast<size_t>(index)];
        card.setData(album.data);
        card.onClick = [detail = album.detail] { OpenDetail(detail); };
        card.setPlayAction([detail = album.detail] { PlayGroup(detail); });
    };
    add(m_title);
    add(m_grid);
    add(m_allSongs);
    add(m_count);
}

void ArtistAlbums::setArtist(const std::string& artist, size_t songCount) {
    SetPageSectionVisible(*this, false);  // Retire focus belonging to old or pooled cards before rebinding.
    m_albums.clear();
    auto const snapshot = Ctl().snap;
    if (snapshot && !artist.empty()) {
        for (auto const& album : snapshot->albums) {
            bool const mine = std::ranges::any_of(album.tracks, [&](int index) {
                return snapshot->tracks[static_cast<size_t>(index)].primaryArtist == artist;
            });
            if (!mine) continue;
            Album item;
            item.data.title = Wide(album.name);
            auto const year = album.year != 0 ? std::to_string(album.year) + "  -  " : std::string{};
            item.data.subtitle =
                Wide(year + std::to_string(album.tracks.size()) + (album.tracks.size() == 1 ? " song" : " songs"));
            if (album.coverTrack >= 0 && std::cmp_less(album.coverTrack, snapshot->tracks.size()))
                FillCover(item.data, snapshot->tracks[static_cast<size_t>(album.coverTrack)], 256);
            item.detail = Detail{.kind = Detail::Album,
                                 .key = snapshot->tracks[static_cast<size_t>(album.tracks.front())].albumKey};
            m_albums.push_back(std::move(item));
        }
    }
    m_grid->setCount(static_cast<int>(m_albums.size()));
    SetPageSectionVisible(*m_title, !m_albums.empty());
    SetPageSectionVisible(*m_grid, !m_albums.empty());
    m_count->setText(std::to_wstring(songCount) + (songCount == 1 ? L" song" : L" songs"));
    SetPageSectionVisible(*this, snapshot && !artist.empty());
    invalidateLayout();
}

Size ArtistAlbums::measure(Size avail) {
    m_gridTop = m_grid->visible ? 48.0f : 0;
    m_gridHeight = m_grid->visible ? m_grid->desired(avail).h : 0;
    return Size{.w = avail.w, .h = m_gridTop + m_gridHeight + 48};
}

void ArtistAlbums::arrange(Rect r) {
    m_bounds = r;
    m_title->arrange(Rect{.x = 16, .y = 12, .w = std::max(0.0f, r.w - 32), .h = 28});
    if (m_grid->visible) m_grid->arrange(Rect{.y = m_gridTop, .w = r.w, .h = m_gridHeight});
    float const countWidth = m_count->desired(Size{.w = r.w, .h = 28}).w;
    float const y = m_gridTop + m_gridHeight + 8;
    m_allSongs->arrange(Rect{.x = 16, .y = y, .w = std::max(0.0f, r.w - 48 - countWidth), .h = 28});
    m_count->arrange(Rect{.x = r.w - 16 - countWidth, .y = y + 5, .w = countWidth, .h = 22});
    setViewport(m_top, m_viewHeight);
}

void ArtistAlbums::setViewport(float top, float viewHeight) {
    m_top = top;
    m_viewHeight = viewHeight;
    m_grid->setViewport(top - m_gridTop, viewHeight);
}
}  // namespace cr
