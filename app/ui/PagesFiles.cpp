// Files: open audio files that are not in the library, and the list of recently opened ones.
#include "core/App.h"
#include "core/Pickers.h"
#include "ui/Panels.h"
#include "util/Text.h"

#include <ctime>

namespace cr {

namespace {

std::string Ago(int64_t t) {
    auto const now = static_cast<int64_t>(std::time(nullptr));
    int64_t const d = std::max<int64_t>(0, now - t);
    if (d < 60) return "just now";
    if (d < 3600) return std::to_string(d / 60) + " min ago";
    if (d < 86400) return std::to_string(d / 3600) + (d / 3600 == 1 ? " hour ago" : " hours ago");
    return std::to_string(d / 86400) + (d / 86400 == 1 ? " day ago" : " days ago");
}

class FilesPage : public ColumnPage {
public:
    FilesPage()
        : ColumnPage(L"Files", L"Play any audio file, even ones that are not in your library", 820),
          m_seen(Ctl().userSerial) {
        auto const hero = std::make_shared<Panel>(false, Panel::PrimaryFaint, 20.0f);
        hero->outline = true;
        hero->padding = Insets(26, 24);
        hero->cross = Align::Center;
        hero->spacing = 20;
        auto const tx = std::make_shared<Stack>(true);
        tx->flex = 1;
        tx->spacing = 6;
        tx->add(IconGlyph(L"\xE8A5", 36));
        TextStyle h;
        h.size = 22;
        h.weight = 700;
        h.trim = false;
        tx->add(std::make_shared<Label>(L"Open audio files", h));
        tx->add(DimLabel(L"MP3, FLAC, WAV, M4A, OGG, AAC and WMA. You can also drag files or folders onto the window.",
                         14, 400));
        hero->add(tx);
        auto const btns = std::make_shared<Stack>(true);
        btns->spacing = 8;
        btns->cross = Align::Stretch;
        btns->add(std::make_shared<Button>(
            L"Choose files...",
            [] {
                auto const files = PickPaths(H()->hwnd(), false, true);
                std::vector<std::string> paths;
                paths.reserve(files.size());
                for (auto const& f : files)
                    paths.push_back(vw::Narrow(f));
                if (!paths.empty()) Ctl().openPaths(paths);
            },
            true));
        btns->add(std::make_shared<Button>(
            L"Add music folder...",
            [] {
                auto dirs = PickPaths(H()->hwnd(), true, false);
                if (!dirs.empty()) Ctl().addLibraryFolder(vw::Narrow(dirs[0]));
            },
            false));
        hero->add(btns);
        fold->addSection(hero);

        TextStyle rs;
        rs.size = 18;
        rs.weight = 700;
        rs.trim = false;
        auto const recent = std::make_shared<Stack>(true);
        recent->spacing = 12;
        recent->cross = Align::Stretch;
        recent->add(std::make_shared<Label>(L"Recently opened", rs));
        m_list = std::make_shared<Stack>(true);
        m_list->spacing = 8;
        m_list->cross = Align::Stretch;
        recent->add(m_list);
        fold->addSection(recent);

        rebuild();
    }

    void tick() override {
        if (Ctl().userSerial != m_seen) {
            m_seen = Ctl().userSerial;
            rebuild();
        }
    }
    void shown() override { rebuild(); }

private:
    void rebuild() {
        m_list->clearChildren();
        const auto& recents = Ctl().user.recents;
        if (recents.empty()) {
            m_list->add(DimLabel(L"Files you open from here will be listed so you can find them again.", 14, 400));
            return;
        }
        for (const vw::RecentFile& r : recents) {
            auto const row = std::make_shared<ClickPanel>();
            row->padding = Insets(14, 8, 8, 8);
            row->cross = Align::Center;
            row->spacing = 14;
            row->height = 58;
            std::string const path = r.path;
            row->onClick = [path = path] { Ctl().openPaths({path}); };
            row->add(IconGlyph(L"\xE8D6", 18));
            auto const t = std::make_shared<Stack>(true);
            t->flex = 1;
            t->spacing = 1;
            TextStyle a;
            a.size = 14.5f;
            a.weight = 600;
            TextStyle b;
            b.size = 12.5f;
            std::wstring const title = vw::Widen(r.title.empty() ? r.path : r.title);
            t->add(std::make_shared<Label>(title, a));
            t->add(std::make_shared<Label>(
                vw::Widen(Ago(r.openedAt) + ((r.sizeBytes != 0u) ? "  -  " + vw::FormatFileSize(r.sizeBytes) : "")), b,
                true));
            row->a11y.name = title;
            row->add(t);
            auto const rm = std::make_shared<IconButton>(
                L"\xE711", 12.0f, 36.0f,
                [path = path] {
                    Ctl().user.removeRecent(path);
                    Ctl().notifyUserChanged();
                },
                false, L"Segoe Fluent Icons");
            rm->a11y.name = L"Remove " + title + L" from this list";
            rm->tooltip = L"Remove from this list";
            row->add(rm);
            m_list->add(row);
        }
    }

    std::shared_ptr<Stack> m_list;
    uint64_t m_seen = 0;
};

}  // namespace

std::shared_ptr<Page> MakeFilesPage() {
    return std::make_shared<FilesPage>();
}

}  // namespace cr
