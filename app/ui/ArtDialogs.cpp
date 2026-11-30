#include "ui/ArtDialogs.h"

#include "core/App.h"
#include "core/Pickers.h"
#include "gfx/Image.h"
#include "ui/Cards.h"
#include "ui/Controls.h"
#include "ui/Panels.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>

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
        Rect r = localBounds();
        p.fillRound(r, 22, Pal().container);
        p.strokeRound(r, 22, 1, WithAlpha(Pal().outlineVar, 0.8f));
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }
};

std::shared_ptr<Stack> ButtonRow(std::vector<std::shared_ptr<Button>> buttons) {
    auto row = std::make_shared<Stack>(false);
    row->spacing = 8;
    row->centerMain = false;
    auto sp = std::make_shared<Spacer>(0.0f, 0.0f, 1.0f);
    row->add(sp);
    for (auto& b : buttons)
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
        auto t = std::make_shared<Stack>(true);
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
        std::weak_ptr<ImageView> wk = m_img;
        std::string key = d.imageKey;
        if (auto b = H()->images().peek(key))
            m_img->setBitmap(b);
        else
            H()->images().request(key, d.imageLoader, [wk, key] {
                if (auto v = wk.lock()) v->setBitmap(H()->images().peek(key));
            });
    }

private:
    std::shared_ptr<ImageView> m_img;
    std::shared_ptr<Label> m_title, m_sub;
};

void ShowSongPicker(uint64_t pid) {
    auto* pl = Ctl().user.findPlaylist(pid);
    if (!pl || !Ctl().snap) return;
    auto songs = std::make_shared<std::vector<int>>();
    for (auto id : pl->tracks) {
        int i = Ctl().snap->indexOf(id);
        if (i >= 0) songs->push_back(i);
    }
    auto card = std::make_shared<ModalCard>(L"Pick a song's cover", 480.0f);
    auto items = std::make_shared<VirtualItems>();
    items->itemHeight = 56;
    items->gapY = 2;
    items->padding = Insets(0, 2, 0, 2);
    items->create = [] { return std::make_shared<ArtRow>(); };
    items->bind = [songs, pid](Widget& w, int i) {
        if (i < 0 || i >= (int)songs->size()) return;
        const vw::Track* t = Ctl().trackAt((*songs)[(size_t)i]);
        if (!t) return;
        auto& row = static_cast<ArtRow&>(w);
        row.setTrack(*t);
        vw::TrackId id = t->id;
        row.onClick = [pid, id] {
            H()->closePopups();
            Ctl().user.setPlaylistCover(pid, id);
            Ctl().notifyUserChanged();
        };
    };
    items->setCount((int)songs->size());
    auto scroll = std::make_shared<ScrollView>();
    scroll->setContent(items);
    scroll->height = 360;
    card->add(scroll);
    card->add(ButtonRow({std::make_shared<Button>(L"Cancel", [] { H()->closePopups(); }, false)}));
    H()->showPopup(card, Point{-1, -1}, true);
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
    Size measure(Size) override { return Size{kSize, kSize}; }
    void setZoom(float z) {
        m_zoom = std::clamp(z, 1.0f, 4.0f);
        clampOffset();
        invalidate();
    }
    float zoom() const { return m_zoom; }
    std::function<void(float)> onZoom;

    void paint(Painter& p) override {
        Rect r = localBounds();
        p.pushClip(r);
        p.fillRect(r, Pal().highest);
        if (m_bmp) {
            float s = scale();
            float w = m_img.width * s, h = m_img.height * s;
            p.bitmap(m_bmp.Get(), Rect{(kSize - w) / 2 + m_ox, (kSize - h) / 2 + m_oy, w, h});
        }
        p.popClip();
        p.strokeRound(r, 0, 2, Pal().primary);
        // thirds
        for (int i = 1; i < 3; ++i) {
            p.fillRect(Rect{kSize * i / 3 - 0.5f, 0, 1, kSize}, Color{1, 1, 1, 0.25f});
            p.fillRect(Rect{0, kSize * i / 3 - 0.5f, kSize, 1}, Color{1, 1, 1, 0.25f});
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
        float s = scale();
        if (s <= 0) return false;
        side = kSize / s;
        sx = m_img.width / 2.0f - (m_ox / s) - side / 2;
        sy = m_img.height / 2.0f - (m_oy / s) - side / 2;
        sx = std::clamp(sx, 0.0f, std::max(0.0f, m_img.width - side));
        sy = std::clamp(sy, 0.0f, std::max(0.0f, m_img.height - side));
        return true;
    }
    const DecodedImage& image() const { return m_img; }

private:
    float scale() const {
        return m_img.width && m_img.height ? std::max(kSize / m_img.width, kSize / m_img.height) * m_zoom : 0.0f;
    }
    void clampOffset() {
        float s = scale();
        float mx = std::max(0.0f, (m_img.width * s - kSize) / 2), my = std::max(0.0f, (m_img.height * s - kSize) / 2);
        m_ox = std::clamp(m_ox, -mx, mx);
        m_oy = std::clamp(m_oy, -my, my);
    }
    DecodedImage m_img;
    ComPtr<ID2D1Bitmap1> m_bmp;
    float m_zoom = 1, m_ox = 0, m_oy = 0, m_gx = 0, m_gy = 0;
    bool m_drag = false;
};

// crops the square out of the decoded pixels, scales it to 512 px and writes a PNG
bool SaveSquarePng(const DecodedImage& img, float sx, float sy, float side, const fs::path& out) {
    ComPtr<IWICImagingFactory> f;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))))
        return false;
    ComPtr<IWICBitmap> src;
    if (FAILED(f->CreateBitmapFromMemory(img.width, img.height, GUID_WICPixelFormat32bppPBGRA, img.width * 4,
                                         (UINT)img.bgra.size(), const_cast<BYTE*>(img.bgra.data()), &src)))
        return false;
    UINT x = (UINT)std::lround(sx), y = (UINT)std::lround(sy), s = (UINT)std::lround(side);
    s = std::max<UINT>(1,
                       std::min({s, img.width - std::min(x, img.width - 1), img.height - std::min(y, img.height - 1)}));
    WICRect rc{(INT)x, (INT)y, (INT)s, (INT)s};
    ComPtr<IWICBitmapClipper> clip;
    if (FAILED(f->CreateBitmapClipper(&clip)) || FAILED(clip->Initialize(src.Get(), &rc))) return false;
    ComPtr<IWICBitmapScaler> sc;
    if (FAILED(f->CreateBitmapScaler(&sc)) ||
        FAILED(sc->Initialize(clip.Get(), 512, 512, WICBitmapInterpolationModeHighQualityCubic)))
        return false;
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(f->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(sc.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                WICBitmapPaletteTypeCustom)))
        return false;
    ComPtr<IWICStream> stream;
    if (FAILED(f->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(out.c_str(), GENERIC_WRITE)))
        return false;
    ComPtr<IWICBitmapEncoder> enc;
    if (FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) ||
        FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)))
        return false;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> bag;
    if (FAILED(enc->CreateNewFrame(&frame, &bag)) || FAILED(frame->Initialize(bag.Get()))) return false;
    frame->SetSize(512, 512);
    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
    frame->SetPixelFormat(&pf);
    if (FAILED(frame->WriteSource(conv.Get(), nullptr))) return false;
    return SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
}

void ShowCropper(uint64_t pid, const std::wstring& file) {
    DecodedImage img = DecodeImageFile(file.c_str(), 2048);
    if (!img.ok()) {
        H()->showToast(L"That picture could not be opened");
        return;
    }
    auto card = std::make_shared<ModalCard>(L"Crop the picture", 400.0f);
    auto view = std::make_shared<CropView>(std::move(img));
    if (!view->ok()) {
        H()->showToast(L"That picture could not be shown");
        return;
    }
    view->margin = Insets(0);
    card->add(view);
    auto zoomRow = std::make_shared<Stack>(false);
    zoomRow->cross = Align::Center;
    zoomRow->spacing = 12;
    zoomRow->add(DimLabel(L"Zoom", 13, 600));
    auto zoom = std::make_shared<Slider>();
    zoom->flex = 1;
    zoom->height = 24;
    zoom->alwaysShowThumb = true;
    zoom->a11y.name = L"Zoom";
    zoom->onChange = [v = view.get()](float val, bool) { v->setZoom(1 + 3 * val); };
    view->onZoom = [z = zoom.get()](float zm) { z->setValue((zm - 1) / 3); };
    zoomRow->add(zoom);
    card->add(zoomRow);
    std::weak_ptr<CropView> wv = view;
    card->add(ButtonRow(
        {std::make_shared<Button>(
             L"Cancel", [] { H()->closePopups(); }, false),
         std::make_shared<Button>(
             L"Use image",
             [pid, wv] {
                 auto v = wv.lock();
                 if (!v) return;
                 float sx, sy, side;
                 if (!v->cropRect(sx, sy, side)) return;
                 fs::path out =
                     ArtDir() /
                     (L"pl_" + std::to_wstring(pid) + L"_" +
                      std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count() / 1000) + L".png");
                 bool ok = SaveSquarePng(v->image(), sx, sy, side, out);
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
    H()->showPopup(card, Point{-1, -1}, true);
}

}  // namespace

void ShowPlaylistArtwork(uint64_t pid) {
    auto* pl = Ctl().user.findPlaylist(pid);
    if (!pl) return;
    bool has = !pl->customArt.empty() || pl->coverTrack != 0;
    std::vector<DialogButton> b;
    b.push_back({L"Cancel", false, nullptr});
    if (has)
        b.push_back({L"Remove artwork", false, [pid] {
                         Ctl().user.clearPlaylistArt(pid);
                         Ctl().notifyUserChanged();
                     }});
    b.push_back({L"Pick from songs", false, [pid] { ShowSongPicker(pid); }});
    b.push_back({L"Choose image...", true, [pid] {
                     auto files = PickPaths(H()->hwnd(), false, false, true);
                     if (!files.empty()) ShowCropper(pid, files[0]);
                 }});
    ShowDialog(L"Playlist artwork", L"Use the cover of one of the songs, or crop your own picture to a square.", b);
}

}  // namespace cr
