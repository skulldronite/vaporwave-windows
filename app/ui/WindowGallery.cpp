#include "core/Anim.h"
#include "core/App.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "ui/WindowInternal.h"
#include "util/File.h"
#include "util/Log.h"
#include "util/Text.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <limits>
#include <utility>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shcore.lib")

namespace cr {

using namespace window_detail;

// a stand-in "cover": a colourful radial pattern, decoded on a worker thread like a real file would be
namespace {

DecodedImage ProceduralCover(int i) {
    DecodedImage img;
    img.width = img.height = 256;
    img.bgra.resize(size_t{256} * 256 * 4);
    float const hue = static_cast<float>(i * 37 % 360) / 360.0f;
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x) {
            float const d = std::sqrt(static_cast<float>((x - 128) * (x - 128) + (y - 128) * (y - 128))) / 180.0f;
            const float r = 0.5f + 0.5f * std::sin(6.28f * (hue + d)),
                        g = 0.5f + 0.5f * std::sin(6.28f * (hue + d + 0.33f)),
                        b = 0.5f + 0.5f * std::sin(6.28f * (hue + d + 0.66f));
            uint8_t* px = &img.bgra[(static_cast<size_t>(y) * 256 + x) * 4];
            px[0] = static_cast<uint8_t>(b * 255);
            px[1] = static_cast<uint8_t>(g * 255);
            px[2] = static_cast<uint8_t>(r * 255);
            px[3] = 255;
        }
    return img;
}
ItemData MakeItem(int i) {
    ItemData d;
    d.title = std::format(L"Song title number {} (feat. Somebody)", i);
    d.subtitle = std::format(L"Artist {}, Another Artist", i % 97);
    d.extra = std::format(L"Album name {} (Deluxe Edition)", i % 211);
    d.duration = std::format(L"{}:{:02}", 2 + i % 4, i % 60);
    int const k = i % 300;
    d.imageKey = "demo" + std::to_string(k);
    d.imageLoader = [k] { return ProceduralCover(k); };
    return d;
}

}  // namespace

void Window::showPage(int i) {
    m_page = i;
    for (size_t k = 0; k < m_pages.size(); ++k)
        m_pages[k]->visible = std::cmp_equal(k, i);
    for (size_t k = 0; k < m_tabs.size(); ++k)
        m_tabs[k]->filled = std::cmp_equal(k, i);
    requestLayout();
    UiaStructureChanged();
}

void Window::buildUi() {
    auto const root = std::make_shared<Stack>(true);
    root->cross = Align::Stretch;
    root->a11y.role = Role::Window;
    root->a11y.name = m_opt.title;
    root->add(std::make_shared<CaptionBar>(L"Vaporwave"));

    // tabs of the phase-1 gallery
    auto const bar = std::make_shared<Stack>(false);
    bar->padding = Insets(16, 8);
    bar->spacing = 8;
    bar->fill = true;
    const wchar_t* names[] = {L"Basics", L"Cover grid", L"Track list", L"Controls"};
    for (int i = 0; i < 4; ++i) {
        auto const b = std::make_shared<Button>(names[i], [this, i] { showPage(i); }, false);
        m_tabs.push_back(b);
        bar->add(b);
    }
    root->add(bar);

    auto const host = std::make_shared<Widget>();  // the pages sit on top of each other; one is visible
    host->flex = 1;

    // ---- page 0: basics
    auto const body = std::make_shared<Stack>(true);
    body->cross = Align::Center;
    body->centerMain = true;
    body->spacing = 14;
    body->fill = true;

    TextStyle big;
    big.size = 46;
    big.weight = 700;
    big.family = L"Segoe UI Variable Display";
    big.trim = false;
    body->add(std::make_shared<Label>(L"Vaporwave", big));
    TextStyle sub;
    sub.size = 15;
    sub.trim = false;
    body->add(std::make_shared<Label>(L"Custom renderer  -  widget kit", sub, true));

    auto const row = std::make_shared<Stack>(false);
    row->spacing = 12;
    row->margin = Insets(0, 14, 0, 0);
    row->add(std::make_shared<Button>(L"Toggle theme", [this] {
        m_opt.theme = Pal().dark ? 1 : 2;
        applyTheme();
        requestFrame();
    }));
    m_bench = std::make_shared<BenchBar>();
    row->add(std::make_shared<Button>(
        L"Run animation test",
        [this] {
            m_bench->running = !m_bench->running;
            m_bench->t0 = NowMs();
            requestFrame();
        },
        true));
    body->add(row);
    m_bench->margin = Insets(0, 16, 0, 0);
    body->add(m_bench);

    TextStyle hint;
    hint.size = 12.5f;
    hint.trim = false;
    auto const note = std::make_shared<Label>(
        L"Idle: no frames are drawn and the process uses no CPU. Tab moves the focus.", hint, true);
    note->margin = Insets(0, 18, 0, 0);
    body->add(note);
    host->add(body);
    m_pages.push_back(body);

    // ---- page 1: a grid of 1663 cards
    {
        auto const items = std::make_shared<VirtualItems>();
        items->grid = true;
        items->cellWidth = 190;
        items->itemHeight = 255;
        items->gapX = 6;
        items->gapY = 6;
        items->padding = Insets(20, 12, 8, 24);
        items->create = [] { return std::make_shared<CoverCard>(); };
        items->bind = [](Widget& w, int i) { dynamic_cast<CoverCard&>(w).setData(MakeItem(i)); };
        items->setCount(1663);
        auto const sv = std::make_shared<ScrollView>();
        sv->setContent(items);
        sv->a11y.role = Role::List;
        sv->a11y.name = L"Albums";
        host->add(sv);
        m_pages.push_back(sv);
    }
    // ---- page 2: a list of 1663 tracks
    {
        auto const items = std::make_shared<VirtualItems>();
        items->itemHeight = 56;
        items->gapY = 2;
        items->padding = Insets(16, 8, 8, 16);
        items->create = [] { return std::make_shared<TrackRow>(); };
        items->bind = [](Widget& w, int i) { dynamic_cast<TrackRow&>(w).setData(MakeItem(i), i % 3 == 0); };
        items->setCount(1663);
        auto const sv = std::make_shared<ScrollView>();
        sv->setContent(items);
        sv->a11y.role = Role::List;
        sv->a11y.name = L"Tracks";
        host->add(sv);
        m_pages.push_back(sv);
    }
    // ---- page 3: the controls
    {
        auto const col = std::make_shared<Stack>(true);
        col->padding = Insets(40, 30);
        col->spacing = 22;
        col->fill = true;
        TextStyle h1;
        h1.size = 26;
        h1.weight = 700;
        h1.trim = false;
        col->add(std::make_shared<Label>(L"Controls", h1));

        TextStyle lab;
        lab.size = 14;
        lab.trim = false;
        auto const sliderRow = std::make_shared<Stack>(false);
        sliderRow->spacing = 16;
        sliderRow->cross = Align::Center;
        auto const sl = std::make_shared<Slider>();
        sl->width = 420;
        sl->a11y.name = L"Volume";
        sl->alwaysShowThumb = true;
        sl->setValue(0.6f);
        auto const val = std::make_shared<Label>(L"60 %", lab, true);
        val->width = 60;
        sl->onChange = [val](float v, bool) { val->setTextNoLayout(std::format(L"{} %", std::lround(v * 100))); };
        sliderRow->add(std::make_shared<Label>(L"Volume", lab));
        sliderRow->add(sl);
        sliderRow->add(val);
        col->add(sliderRow);

        auto const swRow = std::make_shared<Stack>(false);
        swRow->spacing = 16;
        swRow->cross = Align::Center;
        auto const sw = std::make_shared<Switch>(true);
        sw->a11y.name = L"Dark theme";
        sw->onChange = [this](bool on) {
            m_opt.theme = on ? 2 : 1;
            applyTheme();
            requestFrame();
        };
        swRow->add(std::make_shared<Label>(L"Dark theme", lab));
        swRow->add(sw);
        col->add(swRow);

        auto const search = std::make_shared<TextInput>(L"Search songs, artists or albums");
        search->width = 520;
        TextStyle one = lab;
        one.trim = true;
        auto const typed = std::make_shared<Label>(L"Typed: (nothing)", one, true);
        typed->width = 520;
        search->onChange = [typed](const std::wstring& t) { typed->setTextNoLayout(L"Typed: " + t); };
        search->onSubmit = [](const std::wstring& t) { H()->showToast(L"Search: " + t); };
        col->add(search);
        col->add(typed);

        auto const btns = std::make_shared<Stack>(false);
        btns->spacing = 12;
        auto const bMenu = std::make_shared<Button>(L"Open menu", nullptr, false);
        bMenu->tooltip = L"Shows a context menu";
        Button const* bm = bMenu.get();
        bMenu->onClick = [bm] {
            Point const at = bm->toWindow(Point{.x = 0, .y = bm->bounds().h + 4});
            std::vector<MenuItem> items;
            items.push_back({.label = L"Play next", .glyph = L"\xE002", .shortcut = L"Ctrl+N", .onClick = [] {
                                 H()->showToast(L"Play next");
                             }});
            items.push_back({.label = L"Add to queue", .glyph = L"\xE00E", .shortcut = L"", .onClick = [] {
                                 H()->showToast(L"Added to the queue");
                             }});
            items.push_back({.label = L"Add to playlist", .glyph = L"\xE006", .shortcut = L"", .onClick = [] {
                                 H()->showToast(L"Choose a playlist");
                             }});
            MenuItem sep;
            sep.separator = true;
            items.push_back(sep);
            MenuItem const fav{.label = L"Favourite", .glyph = L"\xE00C", .shortcut = L"F", .onClick = [] {
                                   H()->showToast(L"Favourited");
                               }};
            items.push_back(fav);
            MenuItem const dis{.label = L"Delete from library",
                               .glyph = L"",
                               .shortcut = L"",
                               .onClick = nullptr,
                               .separator = false,
                               .enabled = false};
            items.push_back(dis);
            ShowMenu(items, at);
        };
        btns->add(bMenu);
        auto const bDlg = std::make_shared<Button>(
            L"Open dialog",
            [] {
                ShowDialog(
                    L"Remove playlist?",
                    L"This removes the playlist and its custom artwork. Your songs stay in the library.",
                    {{.label = L"Cancel", .primary = false, .onClick = nullptr},
                     {.label = L"Remove", .primary = true, .onClick = [] { H()->showToast(L"Playlist removed"); }}});
            },
            false);
        bDlg->tooltip = L"Shows a modal dialog";
        btns->add(bDlg);
        auto const bToast =
            std::make_shared<Button>(L"Show toast", [] { H()->showToast(L"Saved to your favourites"); }, true);
        bToast->tooltip = L"Shows a short message at the bottom";
        btns->add(bToast);
        col->add(btns);

        TextStyle controlsHint;
        controlsHint.size = 12.5f;
        controlsHint.trim = false;
        col->add(std::make_shared<Label>(
            L"Hover a button for its tooltip. Menus and dialogs close with Esc or a click outside (dialogs: a button).",
            controlsHint, true));
        host->add(col);
        m_pages.push_back(col);
    }
    root->add(host);
    m_root = root;
    showPage(m_opt.page);
}

}  // namespace cr
