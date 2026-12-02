#pragma once
#include "core/App.h"
#include "core/FileAssoc.h"
#include "core/Pickers.h"
#include "ui/Panels.h"
#include "ui/TextInput.h"
#include "util/Log.h"
#include "util/Text.h"

#include <shellapi.h>

#include <cmath>
#include <format>

namespace cr::settings_detail {
class SettingsPage : public ColumnPage {
public:
    SettingsPage() : ColumnPage(L"Settings", L"Make Vaporwave look and sound the way you like", 820) {
        fold->minTwoColumn = 1180;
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
    void buildAppearance();

    void loadEditedColour();

    // the picker values -> swatch, hex field and (optionally) the saved colour of the mode being edited
    void applyCustom(bool writeHex, bool store, bool markKind = true);

    void resetColour();

    void highlight();

    void buildLibrary();

    void refreshFolders();

    void updateScanInfo();

    void buildDefaultPlayer();

    void buildShortcuts();

    void buildAbout();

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
}  // namespace cr::settings_detail
