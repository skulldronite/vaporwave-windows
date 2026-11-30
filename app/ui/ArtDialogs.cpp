#include "ui/ArtDialogs.h"

#include "core/App.h"
#include "core/Pickers.h"
#include "gfx/Image.h"
#include "ui/ArtImage.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Panels.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <utility>

namespace cr {

namespace {

namespace fs = std::filesystem;

fs::path ArtDir() {
    fs::path d = vw::AppDataDir() / L"playlist-art";
    std::error_code ec;
    fs::create_directories(d, ec);
    return d;
}

// ---- a modal card with a title -------------------------------------------------------------------
class ModalCard : public Stack {
public:
    ModalCard(const std::wstring& title, float width) : Stack(true) {
        a11y.role = Role::Pane;
        a11y.name = title;
        padding = Insets(24, 22, 24, 20);
        spacing = 14;
        cross = Align::Stretch;
        this->width = width;
        TextStyle t;
        t.size = 20;
        t.weight = 700;
        t.trim = false;
        add(std::make_shared<Label>(title, t));
    }
    void paint(Painter& p) override {
        Rect const r = localBounds();
        p.fillRound(r, 22, Pal().container);
        p.strokeRound(r, 22, 1, WithAlpha(Pal().outlineVar, 0.8f));
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }
};

std::shared_ptr<Stack> ButtonRow(const std::vector<std::shared_ptr<Button>>& buttons) {
    auto row = std::make_shared<Stack>(false);
    row->spacing = 8;
    row->centerMain = false;
    auto const sp = std::make_shared<Spacer>(0.0f, 0.0f, 1.0f);
    row->add(sp);
    for (auto const& b : buttons)
        row->add(b);
    return row;
}

// ---- pick one of the playlist's songs ----------------------------------------------------------------
class ArtRow : public ClickPanel {
public:
    ArtRow() {
        padding = Insets(8, 6);
        cross = Align::Center;
        spacing = 12;
        height = 56;
        m_img = std::make_shared<ImageView>(8.0f);
        m_img->width = 44;
        m_img->height = 44;
        m_img->placeholder = L"\xE00F";
        add(m_img);
        auto const t = std::make_shared<Stack>(true);
        t->flex = 1;
        t->cross = Align::Stretch;  // the labels are refilled without a layout pass: they must already span the row
        TextStyle a;
        a.size = 14;
        a.weight = 600;
        TextStyle b;
        b.size = 12.5f;
        m_title = std::make_shared<Label>(L"", a);
        m_sub = std::make_shared<Label>(L"", b, true);
        t->add(m_title);
        t->add(m_sub);
        add(t);
    }
    void setTrack(const vw::Track& tr) {
        m_title->setTextNoLayout(Wide(tr.title));
        m_sub->setTextNoLayout(Wide(tr.artist));
        a11y.name = Wide(tr.title) + L", " + Wide(tr.artist);
        ItemData d;
        FillCover(d, tr, 96);
        m_img->noArt = d.imageKey.empty();
        m_img->setBitmap(nullptr);
        if (d.imageKey.empty()) return;
        std::weak_ptr<ImageView> const wk = m_img;
        std::string const key = d.imageKey;
        if (auto const b = H()->images().peek(key))
            m_img->setBitmap(b);
        else
            H()->images().request(key, d.imageLoader, [wk, key = key] {
                if (auto const v = wk.lock()) v->setBitmap(H()->images().peek(key));
            });
    }

private:
    std::shared_ptr<ImageView> m_img;
    std::shared_ptr<Label> m_title, m_sub;
};

void ShowSongPicker(uint64_t pid) {
    auto const* pl = Ctl().user.findPlaylist(pid);
    if ((pl == nullptr) || !Ctl().snap) return;
    auto const songs = std::make_shared<std::vector<int>>();
    for (auto const id : pl->tracks) {
        int const i = Ctl().snap->indexOf(id);
        if (i >= 0) songs->push_back(i);
    }
    auto const card = std::make_shared<ModalCard>(L"Pick a song's cover", 480.0f);
    auto const items = std::make_shared<VirtualItems>();
    items->itemHeight = 56;
    items->gapY = 2;
    items->padding = Insets(0, 2, 0, 2);
    items->create = [] { return std::make_shared<ArtRow>(); };
    items->bind = [songs, pid](Widget& w, int i) {
        if (i < 0 || std::cmp_greater_equal(i, songs->size())) return;
        const vw::Track* t = Ctl().trackAt((*songs)[static_cast<size_t>(i)]);
        if (!t) return;
        auto& row = dynamic_cast<ArtRow&>(w);
        row.setTrack(*t);
        vw::TrackId const id = t->id;
        row.onClick = [pid, id] {
            H()->closePopups();
            Ctl().user.setPlaylistCover(pid, id);
            Ctl().notifyUserChanged();
        };
    };
    items->setCount(static_cast<int>(songs->size()));
    auto const scroll = std::make_shared<ScrollView>();
    scroll->setContent(items);
    scroll->height = 360;
    card->add(scroll);
    card->add(ButtonRow({std::make_shared<Button>(L"Cancel", [] { H()->closePopups(); }, false)}));
    H()->showPopup(card, Point{.x = -1, .y = -1}, true);
}

// ---- the cropper ---------------------------------------------------------------------------------------
class CropView : public Widget {
public:
    static constexpr float kSize = 340;
    explicit CropView(DecodedImage img) : m_img(std::move(img)) {
        width = kSize;
        height = kSize;
        a11y.role = Role::Image;
        a11y.name = L"Picture to crop. Drag to move, scroll to zoom.";
        m_bmp = MakeBitmap(H()->gfx(), m_img);
    }
    bool ok() const { return m_bmp != nullptr; }
    Size measure(Size) override { return Size{.w = kSize, .h = kSize}; }
    void setZoom(float z) {
        m_zoom = std::clamp(z, 1.0f, 4.0f);
        clampOffset();
        invalidate();
    }
    float zoom() const { return m_zoom; }
    std::function<void(float)> onZoom;

    void paint(Painter& p) override {
        Rect const r = localBounds();
        p.pushClip(r);
        p.fillRect(r, Pal().highest);
        if (m_bmp != nullptr) {
            float const s = scale();
            const float w = static_cast<float>(m_img.width) * s, h = static_cast<float>(m_img.height) * s;
            p.bitmap(m_bmp.Get(), Rect{.x = (kSize - w) / 2 + m_ox, .y = (kSize - h) / 2 + m_oy, .w = w, .h = h});
        }
        p.popClip();
        p.strokeRound(r, 0, 2, Pal().primary);
        // thirds
        for (int i = 1; i < 3; ++i) {
            p.fillRect(Rect{.x = kSize * static_cast<float>(i) / 3 - 0.5f, .y = 0, .w = 1, .h = kSize},
                       Color{.r = 1, .g = 1, .b = 1, .a = 0.25f});
            p.fillRect(Rect{.x = 0, .y = kSize * static_cast<float>(i) / 3 - 0.5f, .w = kSize, .h = 1},
                       Color{.r = 1, .g = 1, .b = 1, .a = 0.25f});
        }
    }
    bool pointer(const PointerEvent& e) override {
        if (e.type == PointerEvent::Down && e.button == 1) {
            m_drag = true;
            m_gx = e.pos.x;
            m_gy = e.pos.y;
            H()->capture(this);
            return true;
        }
        if (e.type == PointerEvent::Move && m_drag) {
            m_ox += e.pos.x - m_gx;
            m_oy += e.pos.y - m_gy;
            m_gx = e.pos.x;
            m_gy = e.pos.y;
            clampOffset();
            invalidate();
            return true;
        }
        if (e.type == PointerEvent::Up && m_drag) {
            m_drag = false;
            H()->capture(nullptr);
            return true;
        }
        if (e.type == PointerEvent::Wheel) {
            setZoom(m_zoom * (1 + 0.1f * e.wheel));
            if (onZoom) onZoom(m_zoom);
            return true;
        }
        return false;
    }
    void hover(bool on) override { H()->setCursor(on ? IDC_SIZEALL : IDC_ARROW); }

    // the visible square in source-pixel coordinates
    bool cropRect(float& sx, float& sy, float& side) const {
        float const s = scale();
        if (s <= 0) return false;
        side = kSize / s;
        sx = static_cast<float>(m_img.width) / 2.0f - (m_ox / s) - side / 2;
        sy = static_cast<float>(m_img.height) / 2.0f - (m_oy / s) - side / 2;
        sx = std::clamp(sx, 0.0f, std::max(0.0f, static_cast<float>(m_img.width) - side));
        sy = std::clamp(sy, 0.0f, std::max(0.0f, static_cast<float>(m_img.height) - side));
        return true;
    }
    const DecodedImage& image() const { return m_img; }

private:
    float scale() const {
        return (m_img.width != 0u) && (m_img.height != 0u)
                   ? std::max(kSize / static_cast<float>(m_img.width), kSize / static_cast<float>(m_img.height)) *
                         m_zoom
                   : 0.0f;
    }
    void clampOffset() {
        float const s = scale();
        const float mx = std::max(0.0f, (static_cast<float>(m_img.width) * s - kSize) / 2),
                    my = std::max(0.0f, (static_cast<float>(m_img.height) * s - kSize) / 2);
        m_ox = std::clamp(m_ox, -mx, mx);
        m_oy = std::clamp(m_oy, -my, my);
    }
    DecodedImage m_img;
    ComPtr<ID2D1Bitmap1> m_bmp;
    float m_zoom = 1, m_ox = 0, m_oy = 0, m_gx = 0, m_gy = 0;
    bool m_drag = false;
};

void ShowCropper(uint64_t pid, const std::wstring& file) {
    DecodedImage img = DecodeImageFile(file.c_str(), 2048);
    if (!img.ok()) {
        H()->showToast(L"That picture could not be opened");
        return;
    }
    auto const card = std::make_shared<ModalCard>(L"Crop the picture", 400.0f);
    auto const view = std::make_shared<CropView>(std::move(img));
    if (!view->ok()) {
        H()->showToast(L"That picture could not be shown");
        return;
    }
    view->margin = Insets(0);
    card->add(view);
    auto const zoomRow = std::make_shared<Stack>(false);
    zoomRow->cross = Align::Center;
    zoomRow->spacing = 12;
    zoomRow->add(DimLabel(L"Zoom", 13, 600));
    auto const zoom = std::make_shared<Slider>();
    zoom->flex = 1;
    zoom->height = 24;
    zoom->alwaysShowThumb = true;
    zoom->a11y.name = L"Zoom";
    zoom->onChange = [v = view.get()](float val, bool) { v->setZoom(1 + 3 * val); };
    view->onZoom = [z = zoom.get()](float zm) { z->setValue((zm - 1) / 3); };
    zoomRow->add(zoom);
    card->add(zoomRow);
    std::weak_ptr<CropView> const wv = view;
    card->add(ButtonRow(
        {std::make_shared<Button>(
             L"Cancel", [] { H()->closePopups(); }, false),
         std::make_shared<Button>(
             L"Use image",
             [pid, wv] {
                 auto const v = wv.lock();
                 if (!v) return;
                 float sx = NAN, sy = NAN, side = NAN;
                 if (!v->cropRect(sx, sy, side)) return;
                 fs::path const out =
                     ArtDir() /
                     (L"pl_" + std::to_wstring(pid) + L"_" +
                      std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count() / 1000) + L".png");
                 bool const ok = SaveSquarePng(v->image(), sx, sy, side, out);
                 H()->closePopups();
                 if (!ok) {
                     H()->showToast(L"The picture could not be saved");
                     return;
                 }
                 Ctl().user.setPlaylistImage(pid, vw::PathToUtf8(out));
                 Ctl().notifyUserChanged();
                 H()->showToast(L"Playlist artwork updated");
             },
             true)}));
    H()->showPopup(card, Point{.x = -1, .y = -1}, true);
}

}  // namespace

void ShowPlaylistArtwork(uint64_t pid) {
    auto const* pl = Ctl().user.findPlaylist(pid);
    if (pl == nullptr) return;
    bool const has = !pl->customArt.empty() || pl->coverTrack != 0;
    std::vector<DialogButton> b;
    b.push_back({.label = L"Cancel", .primary = false, .onClick = nullptr});
    if (has)
        b.push_back({.label = L"Remove artwork", .primary = false, .onClick = [pid] {
                         Ctl().user.clearPlaylistArt(pid);
                         Ctl().notifyUserChanged();
                     }});
    b.push_back({.label = L"Pick from songs", .primary = false, .onClick = [pid] { ShowSongPicker(pid); }});
    b.push_back({.label = L"Choose image...", .primary = true, .onClick = [pid] {
                     auto files = PickPaths(H()->hwnd(), false, false, true);
                     if (!files.empty()) ShowCropper(pid, files[0]);
                 }});
    ShowDialog(L"Playlist artwork", L"Use the cover of one of the songs, or crop your own picture to a square.", b);
}

}  // namespace cr
