// Settings: appearance (theme, OLED black, colour theme with a custom colour picker), the music folders, shortcuts and
// about.
#include "core/App.h"
#include "core/FileAssoc.h"
#include "core/Pickers.h"
#include "ui/Panels.h"
#include "ui/TextInput.h"
#include "util/Log.h"
#include "util/Text.h"

#include <shellapi.h>

#include <cmath>

namespace cr {

namespace {

class SettingsPage : public ColumnPage {
public:
    SettingsPage() : ColumnPage(L"Settings", L"Make Vaporwave look and sound the way you like", 820) {
        buildAppearance();
        buildLibrary();
        buildDefaultPlayer();
        buildShortcuts();
        buildAbout();
        refreshFolders();
        highlight();
    }

    void shown() override {
        refreshFolders();
        highlight();
    }
    void tick() override {
        const auto& f = Ctl().user.settings.folders;
        if (f != m_lastFolders)
            refreshFolders();
        else
            updateScanInfo();
    }

private:
    // ---- appearance ---------------------------------------------------------------------------------
    void buildAppearance() {
        auto card = std::make_shared<Panel>(true);
        card->padding = Insets(22, 18, 22, 20);
        card->spacing = 16;
        card->cross = Align::Stretch;
        card->add(SectionHead(L"\xE713", L"Appearance"));
        const vw::Settings& st = Ctl().user.settings;
        m_editMode = Pal().dark ? 1 : 0;

        card->add(DimLabel(L"Theme"));
        m_theme = std::make_shared<Pills>(std::vector<std::wstring>{L"System", L"Light", L"Dark"}, [this](int i) {
            Ctl().user.settings.appearance = i;
            Ctl().user.markDirty();
            H()->applyTheme();
            m_editMode = Pal().dark ? 1 : 0;
            loadEditedColour();
            highlight();
        });
        card->add(m_theme);

        m_oled = SwitchRow(L"OLED black", L"Pure black backgrounds, to save power on OLED screens.", st.oled,
                           [this](bool on) {
                               Ctl().user.settings.oled = on;
                               Ctl().user.markDirty();
                               H()->applyTheme();
                           });
        card->add(m_oled);

        auto head = std::make_shared<Stack>(false);
        head->cross = Align::Center;
        auto lbl = DimLabel(L"Colour theme");
        lbl->flex = 1;
        head->add(lbl);
        m_modeTabs = std::make_shared<Pills>(std::vector<std::wstring>{L"Light", L"Dark"}, [this](int m) {
            m_editMode = m;
            loadEditedColour();
            highlight();
        });
        head->add(m_modeTabs);
        card->add(head);
        m_hint = DimLabel(L"", 12.5f, 400);
        card->add(m_hint);
        m_kinds =
            std::make_shared<Pills>(std::vector<std::wstring>{L"Default", L"Neon Pink", L"Custom"}, [this](int k) {
                Ctl().user.settings.colorKind[m_editMode] = k;
                Ctl().user.markDirty();
                if (m_editMode == (Pal().dark ? 1 : 0)) H()->applyTheme();
                highlight();
            });
        card->add(m_kinds);

        // the custom colour
        m_custom = std::make_shared<Stack>(true);
        m_custom->spacing = 12;
        m_custom->cross = Align::Stretch;
        m_picker = std::make_shared<ColorPicker>();
        m_picker->onChange = [this](float h, float s, float v, bool final) {
            m_h = h;
            m_s = s;
            m_v = v;
            applyCustom(final, true);
        };
        m_custom->add(m_picker);
        auto pick = std::make_shared<Stack>(false);
        pick->cross = Align::Center;
        pick->spacing = 12;
        m_swatch = std::make_shared<ColorDot>(Color{0.3f, 0.5f, 0.85f, 1}, 40.0f, nullptr);
        pick->add(m_swatch);
        m_hex = std::make_shared<TextInput>(L"#RRGGBB");
        m_hex->searchIcon = false;
        m_hex->a11y.name = L"Colour as hex";
        m_hex->width = 120;
        m_hex->onChange = [this](const std::wstring& t0) {
            if (m_syncing) return;
            std::wstring t = t0;
            if (!t.empty() && t[0] == L'#') t.erase(0, 1);
            if (t.size() != 6) return;
            wchar_t* end = nullptr;
            unsigned long rgb = wcstoul(t.c_str(), &end, 16);
            if (!end || *end) return;
            ToHsv(Rgb((uint32_t)rgb), m_h, m_s, m_v);
            m_picker->set(m_h, m_s, m_v);
            applyCustom(true, false);
        };
        pick->add(m_hex);
        auto presets = std::make_shared<Stack>(false);
        presets->spacing = 8;
        presets->cross = Align::Center;
        presets->flex = 1;
        const uint32_t pre[] = {0xFF71CE, 0x01CDFE, 0x05FFA1, 0xB967FF, 0xFF9F43, 0xFF4D6D, 0xFFE66D, 0x4D7CFF};
        for (uint32_t rgb : pre) {
            auto d = std::make_shared<ColorDot>(Rgb(rgb), 28.0f, [this, rgb] {
                ToHsv(Rgb(rgb), m_h, m_s, m_v);
                m_picker->set(m_h, m_s, m_v);
                applyCustom(true, true);
            });
            d->a11y.name = L"Preset colour";
            presets->add(d);
        }
        pick->add(presets);
        auto reset = std::make_shared<Button>(L"Reset", [this] { resetColour(); }, false);
        pick->add(reset);
        m_custom->add(pick);
        card->add(m_custom);

        card->add(SwitchRow(L"Album art colours", L"Now Playing takes its accent from the song's cover.", st.artColors,
                            [](bool on) {
                                Ctl().user.settings.artColors = on;
                                Ctl().user.markDirty();
                            }));
        card->add(SwitchRow(L"Album art colours on the player bar",
                            L"The bar's buttons and sliders take the cover's colour too.", st.barArtColors,
                            [](bool on) {
                                Ctl().user.settings.barArtColors = on;
                                Ctl().user.markDirty();
                            }));
        card->add(SwitchRow(L"Skip intro animation", L"Go straight to your library when the app starts.", st.skipSplash,
                            [](bool on) {
                                Ctl().user.settings.skipSplash = on;
                                Ctl().user.markDirty();
                            }));
        fold->addSection(card);
        loadEditedColour();
    }

    void loadEditedColour() {
        const vw::Settings& st = Ctl().user.settings;
        Color seed{st.customRgb[m_editMode][0], st.customRgb[m_editMode][1], st.customRgb[m_editMode][2], 1};
        ToHsv(seed, m_h, m_s, m_v);
        m_picker->set(m_h, m_s, m_v);
        applyCustom(true, false, false);
    }

    // the picker values -> swatch, hex field and (optionally) the saved colour of the mode being edited
    void applyCustom(bool writeHex, bool store, bool markKind = true) {
        Color c = FromHsv(m_h, m_s, m_v);
        m_swatch->setColor(c);
        if (writeHex) {
            wchar_t b[16];
            swprintf_s(b, L"#%02X%02X%02X", (int)std::lround(c.r * 255), (int)std::lround(c.g * 255),
                       (int)std::lround(c.b * 255));
            m_syncing = true;
            m_hex->setText(b);
            m_syncing = false;
        }
        if (!store) return;
        vw::Settings& st = Ctl().user.settings;
        st.customRgb[m_editMode][0] = c.r;
        st.customRgb[m_editMode][1] = c.g;
        st.customRgb[m_editMode][2] = c.b;
        if (markKind) st.colorKind[m_editMode] = 2;
        Ctl().user.markDirty();
        if (m_editMode == (Pal().dark ? 1 : 0)) H()->applyTheme();
        highlight();
    }

    void resetColour() {
        vw::Settings& st = Ctl().user.settings;
        st.colorKind[m_editMode] = 0;
        st.customRgb[m_editMode][0] = 0.298f;
        st.customRgb[m_editMode][1] = 0.490f;
        st.customRgb[m_editMode][2] = 0.851f;
        Ctl().user.markDirty();
        loadEditedColour();
        if (m_editMode == (Pal().dark ? 1 : 0)) H()->applyTheme();
        highlight();
    }

    void highlight() {
        const vw::Settings& st = Ctl().user.settings;
        m_theme->select(st.appearance);
        m_modeTabs->select(m_editMode);
        m_kinds->select(st.colorKind[m_editMode]);
        bool dark = Pal().dark;
        bool custom = st.colorKind[m_editMode] == 2;
        if (m_oled->visible != dark || m_custom->visible != custom) {
            m_oled->visible = dark;
            m_custom->visible = custom;
            invalidateLayout();
        }
        bool now = m_editMode == (dark ? 1 : 0);
        m_hint->setText(now ? (m_editMode ? L"Used while the app is dark." : L"Used while the app is light.")
                            : (m_editMode ? L"Used when the app is dark. You are in light mode right now."
                                          : L"Used when the app is light. You are in dark mode right now."));
        invalidate();
    }

    // ---- library --------------------------------------------------------------------------------------
    void buildLibrary() {
        auto card = std::make_shared<Panel>(true);
        card->padding = Insets(22, 18, 22, 20);
        card->spacing = 14;
        card->cross = Align::Stretch;
        card->add(SectionHead(L"\xE838", L"Library"));
        card->add(DimLabel(L"Music folders"));
        m_folderList = std::make_shared<Stack>(true);
        m_folderList->spacing = 6;
        m_folderList->cross = Align::Stretch;
        card->add(m_folderList);
        auto actions = std::make_shared<Stack>(false);
        actions->spacing = 8;
        actions->cross = Align::Center;
        actions->add(std::make_shared<Button>(
            L"Add folder",
            [] {
                auto dirs = PickPaths(H()->hwnd(), true, false);
                if (!dirs.empty()) Ctl().addLibraryFolder(vw::Narrow(dirs[0]));
            },
            true));
        actions->add(std::make_shared<Button>(
            L"Rescan",
            [] {
                Ctl().lib.setFolders(Ctl().user.settings.folders);
                Ctl().lib.rescan(false);
                H()->showToast(L"Scanning your library...");
            },
            false));
        actions->add(std::make_shared<Button>(
            L"Rebuild from scratch",
            [] {
                ShowDialog(L"Rebuild library?", L"Every file is read again. This can take a minute for big libraries.",
                           {{L"Cancel", false, nullptr}, {L"Rebuild", true, [] {
                                                              Ctl().lib.setFolders(Ctl().user.settings.folders);
                                                              Ctl().lib.rescan(true);
                                                              H()->showToast(L"Rebuilding the library...");
                                                          }}});
            },
            false));
        card->add(actions);
        m_scanInfo = DimLabel(L"", 13, 400);
        card->add(m_scanInfo);
        fold->addSection(card);
    }

    void refreshFolders() {
        m_lastFolders = Ctl().user.settings.folders;
        m_folderList->clearChildren();
        if (m_lastFolders.empty())
            m_folderList->add(DimLabel(L"No folders yet. Add the folder that holds your music.", 14, 400));
        for (const std::string& f : m_lastFolders) {
            auto row = std::make_shared<Panel>(false, Panel::High, 12.0f);
            row->padding = Insets(14, 4, 6, 4);
            row->cross = Align::Center;
            row->spacing = 12;
            row->add(IconGlyph(L"\xE8B7", 16));
            TextStyle t;
            t.size = 14;
            auto l = std::make_shared<Label>(vw::Widen(f), t);
            l->flex = 1;
            row->add(l);
            std::string path = f;
            auto rm = std::make_shared<IconButton>(
                L"\xE711", 12.0f, 34.0f, [path] { Ctl().removeLibraryFolder(path); }, false, L"Segoe Fluent Icons");
            rm->a11y.name = L"Remove folder " + vw::Widen(f);
            rm->tooltip = L"Remove folder";
            row->add(rm);
            m_folderList->add(row);
        }
        m_lastScan = L"";
        updateScanInfo();
        invalidateLayout();
    }

    void updateScanInfo() {
        std::string s;
        if (Ctl().lib.scanning())
            s = "Scanning... " + std::to_string(Ctl().lib.scanDone()) + " / " + std::to_string(Ctl().lib.scanTotal());
        else
            s = std::to_string(Ctl().snap ? Ctl().snap->tracks.size() : 0) + " songs in your library";
        std::wstring w = vw::Widen(s);
        if (w != m_lastScan) {
            m_lastScan = w;
            m_scanInfo->setTextNoLayout(w);
        }
    }

    // ---- the rest -------------------------------------------------------------------------------------
    void buildDefaultPlayer() {
        auto card = std::make_shared<Panel>(true);
        card->padding = Insets(22, 18, 22, 20);
        card->spacing = 12;
        card->cross = Align::Stretch;
        card->add(SectionHead(L"\xE8D6", L"Default player"));
        card->add(DimLabel(L"Open MP3, FLAC, WAV, M4A and OGG files with Vaporwave when you double-click them. Windows "
                           L"asks you to confirm the choice, so this opens its Default apps page.",
                           13.5f, 400));
        auto b = std::make_shared<Button>(L"Set as default player", [] { OpenDefaultAppsSettings(); }, true);
        card->add(b);
        fold->addSection(card);
    }

    void buildShortcuts() {
        auto card = std::make_shared<Panel>(true);
        card->padding = Insets(22, 18, 22, 20);
        card->spacing = 10;
        card->cross = Align::Stretch;
        card->add(SectionHead(L"\xE765", L"Shortcuts"));
        const wchar_t* rows[][2] = {
            {L"Space", L"Play / pause"},
            {L"N / P", L"Next / previous song"},
            {L"Right / Left", L"Skip 5 seconds"},
            {L"M", L"Mute"},
            {L"S / R", L"Shuffle / repeat"},
            {L"Esc", L"Close Now Playing"},
            {L"Alt + Left", L"Back"},
            {L"Media keys", L"Work even when the app is in the background"},
        };
        for (auto& row : rows) {
            auto r = std::make_shared<Stack>(false);
            r->cross = Align::Center;
            r->spacing = 18;
            auto key = std::make_shared<Panel>(false, Panel::High, 8.0f);
            key->padding = Insets(10, 3);
            key->width = 150;
            TextStyle ks;
            ks.size = 12.5f;
            ks.weight = 650;
            ks.trim = false;
            key->add(std::make_shared<Label>(row[0], ks));
            r->add(key);
            TextStyle ds;
            ds.size = 14;
            ds.trim = false;
            auto d = std::make_shared<Label>(row[1], ds, true);
            d->flex = 1;
            r->add(d);
            card->add(r);
        }
        fold->addSection(card);
    }

    void buildAbout() {
        auto card = std::make_shared<Panel>(true);
        card->padding = Insets(22, 18, 22, 20);
        card->spacing = 10;
        card->cross = Align::Stretch;
        card->add(SectionHead(L"\xE946", L"About"));
        TextStyle t;
        t.size = 15;
        t.weight = 650;
        t.trim = false;
        card->add(std::make_shared<Label>(L"Vaporwave for Windows  -  version 3.0", t));
        card->add(DimLabel(
            L"Drawn with Direct2D and DirectWrite. Audio engine: miniaudio, Signalsmith Stretch (tempo/pitch), "
            L"stb_vorbis, Windows Media Foundation. All bundled libraries are MIT or public domain.",
            13.5f, 400));
        card->add(std::make_shared<Button>(
            L"Open data folder",
            [] { ShellExecuteW(nullptr, L"open", vw::AppDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); }, false));
        fold->addSection(card);
    }

    std::shared_ptr<Pills> m_theme, m_modeTabs, m_kinds;
    std::shared_ptr<Stack> m_oled, m_custom, m_folderList;
    std::shared_ptr<Label> m_hint, m_scanInfo;
    std::shared_ptr<ColorPicker> m_picker;
    std::shared_ptr<ColorDot> m_swatch;
    std::shared_ptr<TextInput> m_hex;
    std::vector<std::string> m_lastFolders;
    std::wstring m_lastScan;
    float m_h = 330, m_s = 0.65f, m_v = 0.85f;
    int m_editMode = 1;
    bool m_syncing = false;
};

}  // namespace

std::shared_ptr<Page> MakeSettingsPage() {
    return std::make_shared<SettingsPage>();
}

}  // namespace cr
