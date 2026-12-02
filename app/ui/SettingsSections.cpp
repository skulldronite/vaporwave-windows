#include "ui/SettingsInternal.h"

namespace cr::settings_detail {

void SettingsPage::buildDefaultPlayer() {
    auto const card = std::make_shared<Panel>(true);
    card->padding = Insets(22, 18, 22, 20);
    card->spacing = 12;
    card->cross = Align::Stretch;
    card->add(SectionHead(L"\xE8D6", L"Default player"));
    card->add(DimLabel(L"Open MP3, FLAC, WAV, M4A and OGG files with Vaporwave when you double-click them. Windows "
                       L"asks you to confirm the choice, so this opens its Default apps page.",
                       13.5f, 400));
    auto const b = std::make_shared<Button>(L"Set as default player", [] { OpenDefaultAppsSettings(); }, true);
    card->add(b);
    fold->addSection(card, false, 1);
}

void SettingsPage::buildShortcuts() {
    auto const card = std::make_shared<Panel>(true);
    card->padding = Insets(22, 18, 22, 20);
    card->spacing = 10;
    card->cross = Align::Stretch;
    card->add(SectionHead(L"\xE765", L"Shortcuts"));
    const wchar_t* const rows[][2] = {
        {L"Space", L"Play / pause"},
        {L"Ctrl + Right / Left", L"Next / previous song"},
        {L"N / P", L"Next / previous song"},
        {L"Right / Left", L"Skip 5 seconds"},
        {L"Up / Down", L"Volume"},
        {L"M", L"Mute"},
        {L"S / R", L"Shuffle / repeat"},
        {L"Ctrl + F or /", L"Search"},
        {L"Esc", L"Close Now Playing or clear search"},
        {L"Alt + Left", L"Back"},
        {L"Backspace", L"Back"},
        {L"Media keys", L"Work even when the app is in the background"},
    };
    for (auto const& row : rows) {
        auto const r = std::make_shared<Stack>(false);
        r->cross = Align::Center;
        r->spacing = 18;
        auto const key = std::make_shared<Panel>(false, Panel::High, 8.0f);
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
        auto const d = std::make_shared<Label>(row[1], ds, true);
        d->flex = 1;
        r->add(d);
        card->add(r);
    }
    fold->addSection(card, false, 1);
}

void SettingsPage::buildAbout() {
    auto const card = std::make_shared<Panel>(true);
    card->padding = Insets(22, 18, 22, 20);
    card->spacing = 10;
    card->cross = Align::Stretch;
    card->add(SectionHead(L"\xE946", L"About"));
    TextStyle t;
    t.size = 15;
    t.weight = 650;
    t.trim = false;
    card->add(std::make_shared<Label>(L"Vaporwave for Windows  -  version 3.0", t));
    card->add(
        DimLabel(L"Drawn with Direct2D and DirectWrite. Audio engine: miniaudio, Signalsmith Stretch (tempo/pitch), "
                 L"stb_vorbis, Windows Media Foundation. All bundled libraries are MIT or public domain.",
                 13.5f, 400));
    card->add(std::make_shared<Button>(
        L"Open data folder",
        [] { ShellExecuteW(nullptr, L"open", vw::AppDataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); }, false));
    fold->addSection(card, false, 0);
}

}  // namespace cr::settings_detail
