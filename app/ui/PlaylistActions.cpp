#include "ui/PlaylistActions.h"

#include "core/App.h"
#include "ui/ArtDialogs.h"
#include "ui/Icons.h"
#include "util/Text.h"

#include <utility>

namespace cr {
namespace {
class ArtworkButton : public IconButton {
public:
    ArtworkButton() : IconButton(icon::Edit, 15.0f, 38.0f, nullptr, true, L"Segoe Fluent Icons") {
        a11y.name = L"Change artwork";
        tooltip = a11y.name;
        setTint(Color{.r = 0, .g = 0, .b = 0, .a = 0.72f});
    }
};
class PlaylistCover : public Widget {
public:
    PlaylistCover(std::shared_ptr<ImageView> image, uint64_t id) {
        add(std::move(image));
        auto const edit = std::make_shared<ArtworkButton>();
        edit->onClick = [id, button = edit.get()] {
            ShowPlaylistArtworkMenu(id, button->toWindow(Point{.y = button->bounds().h + 4}));
        };
        add(edit);
    }
    void arrange(Rect rect) override {
        m_bounds = rect;
        m_kids[0]->arrange(localBounds());
        m_kids[1]->arrange(Rect{.x = rect.w - 48, .y = rect.h - 48, .w = 38, .h = 38});
    }
};
}  // namespace

void PlayPlaylist(uint64_t id, bool shuffle) {
    auto const* playlist = Ctl().user.findPlaylist(id);
    if (playlist == nullptr || !Ctl().snap) return;
    std::vector<int> tracks;
    for (auto const track : playlist->tracks) {
        int const index = Ctl().snap->indexOf(track);
        if (index >= 0) tracks.push_back(index);
    }
    if (tracks.empty()) {
        H()->showToast(L"This playlist is empty");
        return;
    }
    if (shuffle)
        Ctl().shuffleIndices(tracks);
    else
        Ctl().playIndices(tracks, 0);
}
void RenamePlaylist(uint64_t id) {
    auto const* playlist = Ctl().user.findPlaylist(id);
    if (playlist == nullptr) return;
    ShowTextDialog(L"Rename playlist", L"Playlist name", Wide(playlist->name), L"Rename",
                   [id](const std::wstring& name) {
                       if (Ctl().user.findPlaylist(id) == nullptr) return;
                       Ctl().user.renamePlaylist(id, vw::Narrow(name));
                       Ctl().notifyUserChanged();
                   });
}
void DeletePlaylist(uint64_t id, const std::function<void()>& onDeleted) {
    auto const* playlist = Ctl().user.findPlaylist(id);
    if (playlist == nullptr) return;
    ShowDialog(L"Delete playlist?",
               L"\"" + Wide(playlist->name) + L"\" will be deleted. Your songs stay in the library.",
               {{.label = L"Cancel", .primary = false, .onClick = nullptr},
                {.label = L"Delete", .primary = true, .onClick = [id, onDeleted] {
                     if (Ctl().user.findPlaylist(id) == nullptr) return;
                     Ctl().user.deletePlaylist(id);
                     Ctl().notifyUserChanged();
                     H()->showToast(L"Playlist deleted");
                     if (onDeleted) onDeleted();
                 }}});
}
void AddPlaylistActions(Widget& actions, uint64_t id, const std::function<void()>& onDeleted) {
    auto const rename = std::make_shared<IconButton>(
        icon::Edit, 15.0f, 40.0f, [id] { RenamePlaylist(id); }, false, L"Segoe Fluent Icons");
    rename->a11y.name = L"Rename";
    rename->tooltip = L"Rename";
    actions.add(rename);
    auto const remove = std::make_shared<IconButton>(
        icon::Delete, 15.0f, 40.0f, [id, onDeleted] { DeletePlaylist(id, onDeleted); }, false, L"Segoe Fluent Icons");
    remove->a11y.name = L"Delete playlist";
    remove->tooltip = remove->a11y.name;
    actions.add(remove);
}
std::shared_ptr<Widget> MakePlaylistCover(std::shared_ptr<ImageView> image, uint64_t id) {
    return std::make_shared<PlaylistCover>(std::move(image), id);
}
}  // namespace cr
