#include "ui/NowPlaying.h"

#include "core/App.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace cr {

namespace {

Color g_npAccent{-1, 0, 0,
                 1};  // the player's accent colour (the cover's colour, or the theme's), for widgets drawn inside it

// ------------------------------------------------------------------------------------------------------- small widgets
class ClickImage : public ImageView {
public:
    explicit ClickImage(float radius) : ImageView(radius) {}
    bool pointer(const PointerEvent& e) override {
        if (!onClick) return false;
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            onClick();
            return true;
        }
        return e.type == PointerEvent::Down && e.button == 1;
    }
    void hover(bool on) override {
        if (onClick) H()->setCursor(on ? IDC_HAND : IDC_ARROW);
    }
    std::function<void()> onClick;
};

// one row of the queue: grip, cover, title, artist, remove button
class QueueRow : public Widget {
public:
    QueueRow() {
        m_img = std::make_shared<ImageView>(8.0f);
        m_img->placeholder = mat::MusicNote;
        TextStyle t;
        t.size = 14;
        t.weight = 600;
        TextStyle s;
        s.size = 12.5f;
        m_title = std::make_shared<Label>(L"", t);
        m_sub = std::make_shared<Label>(L"", s, true);
        add(m_img);
        add(m_title);
        add(m_sub);
        a11y.role = Role::ListItem;
        focusable = true;
    }
    void arrange(Rect r) override {
        m_bounds = r;
        m_img->arrange(Rect{46, 8, 40, 40});
        float w = std::max(40.0f, r.w - 96 - 52);
        m_title->arrange(Rect{98, 8, w, 20});
        m_sub->arrange(Rect{98, 29, w, 18});
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        float hv = m_hover.value();
        p.save();
        if (m_dragging) p.translate(0, m_dy);
        Rect r = localBounds();
        if (m_dragging) {
            p.fillRound(Rect{r.x - 2, r.y - 2, r.w + 4, r.h + 4}, 14, Color{0, 0, 0, 0.25f});
            p.fillRound(r, 12, pal.highest);
        } else if (m_current)
            p.fillRound(r, 12, pal.primaryFaint);
        else if (hv > 0.01f)
            p.fillRound(r, 12, WithAlpha(pal.dark ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1}, 0.06f * hv));
        paintChildren(p);
        // grip (three short lines) and the remove cross
        Color gc = WithAlpha(pal.textDim, 0.5f + 0.4f * hv);
        for (int i = 0; i < 3; ++i)
            p.fillRound(Rect{16, 20 + i * 5.0f, 16, 1.8f}, 0.9f, gc);
        if (hv > 0.01f && !m_dragging) {
            TextStyle ic;
            ic.family = H()->text().hasSystemFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
            ic.size = 12;
            ic.trim = false;
            ic.align = DWRITE_TEXT_ALIGNMENT_CENTER;
            auto l = p.text().layout(L"\xE711", ic, 32, 32);
            p.drawText(l.Get(), Point{r.w - 44, 16}, WithAlpha(m_overRemove ? pal.text : pal.textDim, hv));
        }
        p.restore();
        if (m_mark != 0) p.fillRound(Rect{8, m_mark < 0 ? -2.0f : r.h, r.w - 16, 3}, 1.5f, pal.primary);
    }
    bool pointer(const PointerEvent& e) override {
        const bool inGrip = e.pos.x < 44;                 // the drag handle on the left
        const bool inRemove = e.pos.x > m_bounds.w - 52;  // the remove button on the right
        if (e.type == PointerEvent::Move && !m_dragging) {
            bool over = inRemove;
            if (over != m_overRemove) {
                m_overRemove = over;
                invalidate();
            }
            return false;
        }
        if (m_dragging) {
            if (e.type == PointerEvent::Move) {
                m_dy = e.pos.y - m_grabY;
                invalidate();
                if (dragMove) dragMove(m_pos, m_dy);
                return true;
            }
            if (e.type == PointerEvent::Up) {
                m_dragging = false;
                H()->capture(nullptr);
                invalidate();
                if (dragEnd) dragEnd(m_pos, m_dy);
                m_dy = 0;
                return true;
            }
            return true;
        }
        if (e.type == PointerEvent::Down && e.button == 1) {
            if (inGrip) {
                m_dragging = true;
                m_grabY = e.pos.y;
                m_dy = 0;
                H()->capture(this);
                invalidate();
                return true;
            }
            return true;
        }
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            if (inRemove) {
                if (onRemove) onRemove(m_pos);
            } else if (onPlay)
                onPlay(m_pos);
            return true;
        }
        return false;
    }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        if (!on) m_overRemove = false;
        invalidate();
    }
    void setData(int pos, const vw::Track* t, bool current) {
        m_pos = pos;
        m_current = current;
        ItemData d;
        if (t) {
            m_title->setTextNoLayout(Wide(t->title));
            m_sub->setTextNoLayout(Wide(t->artist));
            FillCover(d, *t, 96);
            a11y.name = Wide(t->title) + L", " + Wide(t->artist);
        } else {
            m_title->setTextNoLayout(L"");
            m_sub->setTextNoLayout(L"");
        }
        m_title->setColor(current ? (g_npAccent.r >= 0 ? g_npAccent : Pal().primary) : Pal().text);
        m_img->noArt = d.imageKey.empty();
        m_img->setBitmap(nullptr);
        m_mark = 0;
        m_dragging = false;
        m_dy = 0;
        if (!d.imageKey.empty()) {
            std::weak_ptr<ImageView> wk = m_img;
            std::string key = d.imageKey;
            int token = ++m_token;
            if (auto b = H()->images().peek(key))
                m_img->setBitmap(b);
            else {
                std::weak_ptr<QueueRow> self = std::static_pointer_cast<QueueRow>(shared_from_this());
                H()->images().request(key, d.imageLoader, [self, wk, key, token]() {
                    auto s = self.lock();
                    if (s && s->m_token == token)
                        if (auto v = wk.lock()) v->setBitmap(H()->images().peek(key));
                });
            }
        }
        invalidate();
    }
    void setMark(int m) {
        if (m != m_mark) {
            m_mark = m;
            invalidate();
        }
    }  // -1: drop line above, +1: below
    int pos() const { return m_pos; }
    std::function<void(int)> onPlay, onRemove;
    std::function<void(int, float)> dragMove, dragEnd;

private:
    std::shared_ptr<ImageView> m_img;
    std::shared_ptr<Label> m_title, m_sub;
    AnimatedFloat m_hover{0};
    int m_pos = 0, m_mark = 0, m_token = 0;
    float m_dy = 0, m_grabY = 0;
    bool m_current = false, m_dragging = false, m_overRemove = false;
};

class LyricRow : public Widget {
public:
    LyricRow() { a11y.role = Role::ListItem; }
    void paint(Painter& p) override {
        TextStyle s;
        s.size = m_active ? 22.0f : 19.0f;
        s.weight = m_active ? 700 : 500;
        s.trim = false;
        auto l = p.text().layout(m_text, s, std::max(10.0f, m_bounds.w - 32));
        DWRITE_TEXT_METRICS tm{};
        l->GetMetrics(&tm);
        float hv = m_hover.value();
        Color c =
            m_active ? (g_npAccent.r >= 0 ? g_npAccent : Pal().primary) : WithAlpha(Pal().textDim, 0.55f + 0.35f * hv);
        p.drawText(l.Get(), Point{16, (m_bounds.h - tm.height) / 2}, c);
    }
    bool pointer(const PointerEvent& e) override {
        if (e.type == PointerEvent::Up && e.button == 1 && localBounds().contains(e.pos)) {
            if (onClick) onClick(m_index);
            return true;
        }
        return e.type == PointerEvent::Down && e.button == 1;
    }
    void hover(bool on) override {
        m_hover.animateTo(on ? 1.0f : 0.0f, 110);
        H()->setCursor(on ? IDC_HAND : IDC_ARROW);
        invalidate();
    }
    void setLine(int index, const std::wstring& text, bool active) {
        m_index = index;
        m_text = text;
        m_active = active;
        a11y.name = text;
        invalidate();
    }
    std::function<void(int)> onClick;

private:
    std::wstring m_text;
    int m_index = 0;
    bool m_active = false;
    AnimatedFloat m_hover{0};
};

// the soft glow behind the cover: two blurred rounded squares (wide and tight) used as masks for the cover's colour
struct GlowMasks {
    uint32_t gen = 0;
    ComPtr<ID2D1Bitmap1> wide, tight;
    static constexpr float kCover = 400, kSize = 1000;
};

ComPtr<ID2D1Bitmap1> MakeMask(Gfx& g, float blur) {
    ID2D1DeviceContext* dc = g.dc();
    const UINT M = (UINT)GlowMasks::kSize;
    auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                         D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    ComPtr<ID2D1Bitmap1> src, dst;
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(M, M), nullptr, 0, props, &src)) ||
        FAILED(dc->CreateBitmap(D2D1::SizeU(M, M), nullptr, 0, props, &dst)))
        return nullptr;
    ComPtr<ID2D1Image> old;
    dc->GetTarget(&old);
    ComPtr<ID2D1SolidColorBrush> white;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
    float a = (GlowMasks::kSize - GlowMasks::kCover) / 2, b = a + GlowMasks::kCover;
    dc->SetTarget(src.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(a, a, b, b), 19, 19), white.Get());
    dc->EndDraw();
    ComPtr<ID2D1Effect> fx;
    dc->CreateEffect(CLSID_D2D1GaussianBlur, &fx);
    fx->SetInput(0, src.Get());
    fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, blur);
    dc->SetTarget(dst.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    dc->DrawImage(fx.Get());
    dc->EndDraw();
    dc->SetTarget(old.Get());
    return dst;
}

}  // namespace

// ------------------------------------------------------------------------------------------------------------ the view
struct NowPlayingView::Impl {
    NowPlayingView& np;
    explicit Impl(NowPlayingView& n) : np(n) {}

    std::shared_ptr<IconButton> closeBtn, panelBtn, shuffle, prev, back5, play, fwd5, next, repeat, addPl, slowed,
        heart, nightcore, mute;
    std::shared_ptr<Slider> seek, volume;
    std::shared_ptr<Label> title, sub, pos, dur, panelTitle, plainLabel, lyricsNone;
    std::shared_ptr<ClickImage> cover, prevCover, nextCover;
    std::shared_ptr<Widget> panel;
    std::shared_ptr<Button> tabQueue, tabLyrics, clear;
    std::shared_ptr<VirtualItems> qItems, lyItems;
    std::shared_ptr<ScrollView> qScroll, lyScroll, plainScroll;

    bool panelOpen = false, geomDirty = true;
    int tab = 0;  // 0 queue, 1 lyrics
    AnimatedFloat split{0}, glowPlay{0}, slide{1}, accT{1};
    float slideDir = 1;
    Color accA, accB;
    uint64_t seenTrack = ~0ull, seenQueue = ~0ull, seenUser = ~0ull;
    int lastSec = -1, lastDur = -1, lastRepeat = -1, lastLine = -2;
    bool ready = false;
    vw::TrackId shownId = 0;
    bool lastPlaying = false, lastShuffle = false, lastFav = false, lastMuted = false, hasPrev = false, hasNext = false,
         lastLyrics = false;
    float lastVol = -1, lastSpeed = -1;
    std::string coverKey;
    int coverPx =
        0;  // decode size of the big cover (about its on-screen size: the GPU shows minified pictures with sparkles)
    int wantPx() const { return std::clamp((int)std::ceil(carS * H()->scale() / 16.0f) * 16, 256, 1280); }
    void loadCover();
    uint64_t token = 0;
    bool accentSet = false;
    GlowMasks glow;
    Rect artSlot{}, panelRect{};
    float carS = 0, carDx = 0, carSide = 0;
    int dragFrom = -1;

    void build();
    void place();
    void updateTrack();
    void updateQueue();
    void updateLyrics(double posSec);
    void setPanel(bool on);
    void setTab(int t);
    void ensureGlow();
    Color accent() const { return Ctl().user.settings.artColors ? Mix(accA, accB, accT.value()) : Pal().primary; }
    void setAccent(Color c) {
        accA = accent();
        accB = c;
        accT.set(0);
        accT.animateTo(1, 500);
    }
    void sideCover(bool prevSide);
    int queueCount() const { return (int)Ctl().queue.items().size(); }
    void queueDrag(int from, float dy, bool drop);
};

static const Color *g_accA = nullptr, *g_accB = nullptr;
static const AnimatedFloat* g_accT = nullptr;

NowPlayingView::NowPlayingView() : m(std::make_unique<Impl>(*this)) {
    g_accA = &m->accA;
    g_accB = &m->accB;
    g_accT = &m->accT;
    a11y.role = Role::Pane;
    a11y.name = L"Now playing";
    visible = false;
    m->build();
}
NowPlayingView::~NowPlayingView() {
    g_accA = g_accB = nullptr;
    g_accT = nullptr;
}

bool PlayerArtColor(Color& c, bool& moving) {
    if (!g_accA) return false;
    c = Mix(*g_accA, *g_accB, g_accT->value());
    moving = g_accT->moving();
    return true;
}

void NowPlayingView::Impl::build() {
    auto& c = np;
    auto addTo = [&](std::shared_ptr<Widget> w) { c.add(w); };
    TextStyle t;
    t.size = 28;
    t.weight = 750;
    t.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    TextStyle s;
    s.size = 15;
    s.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    TextStyle tm;
    tm.size = 12.5f;
    tm.trim = false;
    title = std::make_shared<Label>(L"Nothing playing", t);
    sub = std::make_shared<Label>(L"", s, true);
    pos = std::make_shared<Label>(L"0:00", tm, true);
    TextStyle right = tm;
    right.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
    pos->style = right;
    dur = std::make_shared<Label>(L"0:00", tm, true);

    cover = std::make_shared<ClickImage>(26.0f);
    cover->placeholder = mat::MusicNote;
    prevCover = std::make_shared<ClickImage>(20.0f);
    nextCover = std::make_shared<ClickImage>(20.0f);
    prevCover->onClick = [] { Ctl().prevTrack(); };
    nextCover->onClick = [] { Ctl().nextTrack(); };
    prevCover->a11y.name = L"Previous song";
    nextCover->a11y.name = L"Next song";
    prevCover->a11y.role = Role::Button;
    nextCover->a11y.role = Role::Button;
    prevCover->tooltip = L"Previous song";
    nextCover->tooltip = L"Next song";

    closeBtn = std::make_shared<IconButton>(mat::KeyboardArrowDown, 30.0f, 48.0f, [&c] { c.close(); });
    closeBtn->a11y.name = L"Close the full-screen player";
    closeBtn->tooltip = L"Close";
    panelBtn = std::make_shared<IconButton>(mat::QueueMusic, 24.0f, 44.0f, [this] { setPanel(!panelOpen); });
    panelBtn->a11y.name = L"Queue and lyrics";
    panelBtn->tooltip = L"Queue and lyrics";

    shuffle =
        std::make_shared<IconButton>(mat::Shuffle, 24.0f, 44.0f, [] { Ctl().setShuffle(!Ctl().queue.shuffle()); });
    shuffle->a11y.name = L"Shuffle";
    shuffle->tooltip = L"Shuffle";
    prev = std::make_shared<IconButton>(mat::SkipPrevious, 32.0f, 48.0f, [] { Ctl().prevTrack(); });
    prev->bumpOnClick();
    prev->a11y.name = L"Previous";
    prev->tooltip = L"Previous";
    back5 = std::make_shared<IconButton>(mat::SeekBack, 28.0f, 44.0f, [] { Ctl().seekRelative(-5); });
    back5->spinOnClick(-1);
    back5->setBadge(L"5");
    back5->a11y.name = L"Back 5 seconds";
    back5->tooltip = L"Back 5 seconds";
    play = std::make_shared<IconButton>(
        mat::Play, 30.0f, 68.0f,
        [this] {
            Ctl().togglePlay();
            play->setPlaying(Ctl().audio.playing());
        },
        true);
    play->enableMorph(false);
    play->a11y.name = L"Play";
    play->tooltip = L"Play / Pause";
    fwd5 = std::make_shared<IconButton>(mat::SeekForward, 28.0f, 44.0f, [] { Ctl().seekRelative(5); });
    fwd5->spinOnClick(1);
    fwd5->setBadge(L"5");
    fwd5->a11y.name = L"Forward 5 seconds";
    fwd5->tooltip = L"Forward 5 seconds";
    next = std::make_shared<IconButton>(mat::SkipNext, 32.0f, 48.0f, [] { Ctl().nextTrack(); });
    next->bumpOnClick();
    next->a11y.name = L"Next";
    next->tooltip = L"Next";
    repeat = std::make_shared<IconButton>(mat::Repeat, 24.0f, 44.0f, [] { Ctl().cycleRepeat(); });
    repeat->a11y.name = L"Repeat";
    repeat->tooltip = L"Repeat";
    addPl = std::make_shared<IconButton>(mat::AddCircle, 28.0f, 44.0f, [this] {
        if (Ctl().hasCur) ShowAddToPlaylistMenu(Ctl().cur.id, addPl->toWindow(Point{0, -4}));
    });
    addPl->a11y.name = L"Add to playlist";
    addPl->tooltip = L"Add to playlist";
    slowed = std::make_shared<IconButton>(mat::Bedtime, 22.0f, 40.0f, [] {
        bool on = std::abs(Ctl().audio.speed() - 0.85f) < 0.01f;
        float v = on ? 1.0f : 0.85f;
        Ctl().audio.setSpeed(v);
        Ctl().audio.setPitch(v);
        Ctl().user.settings.speed = v;
        Ctl().user.settings.pitch = v;
        Ctl().user.markDirty();
    });
    slowed->a11y.name = L"Slowed (0.85x)";
    slowed->tooltip = L"Slowed (0.85x)";
    heart = std::make_shared<IconButton>(mat::FavoriteBorder, 28.0f, 46.0f, [] {
        if (Ctl().hasCur) Ctl().toggleFavourite(Ctl().cur.id);
    });
    heart->a11y.name = L"Favourite";
    heart->tooltip = L"Favourite";
    nightcore = std::make_shared<IconButton>(mat::Bolt, 22.0f, 40.0f, [] {
        bool on = std::abs(Ctl().audio.speed() - 1.25f) < 0.01f;
        float v = on ? 1.0f : 1.25f;
        Ctl().audio.setSpeed(v);
        Ctl().audio.setPitch(v);
        Ctl().user.settings.speed = v;
        Ctl().user.settings.pitch = v;
        Ctl().user.markDirty();
    });
    nightcore->a11y.name = L"Nightcore (1.25x)";
    nightcore->tooltip = L"Nightcore (1.25x)";
    mute = std::make_shared<IconButton>(
        L"\xE767", 20.0f, 40.0f, [] { Ctl().setMuted(!Ctl().muted()); }, false, L"Segoe Fluent Icons");
    mute->a11y.name = L"Mute";
    mute->tooltip = L"Mute";
    seek = std::make_shared<Slider>();
    seek->alwaysShowThumb = true;
    seek->a11y.name = L"Seek";
    seek->onChange = [this](float v, bool final) {
        double d = Ctl().audio.duration();
        if (final)
            Ctl().seekTo(v * d);
        else
            pos->setTextNoLayout(Wide(vw::FormatDuration(v * d)));
    };
    volume = std::make_shared<Slider>();
    volume->a11y.name = L"Volume";
    volume->onChange = [](float v, bool) { Ctl().setVolume(v); };

    // ---- the side panel
    panel = std::make_shared<Widget>();
    panel->a11y.role = Role::Pane;
    panel->a11y.name = L"Queue and lyrics";
    tabQueue = std::make_shared<Button>(L"Queue", [this] { setTab(0); }, true);
    tabLyrics = std::make_shared<Button>(L"Lyrics", [this] { setTab(1); }, false);
    clear = std::make_shared<Button>(
        L"Clear upcoming",
        [] {
            Ctl().queue.clearUpcoming();
            ++Ctl().queueSerial;
        },
        false);
    TextStyle pt;
    pt.size = 15;
    pt.weight = 600;
    pt.trim = false;
    panelTitle = std::make_shared<Label>(L"Queue", pt, true);
    qItems = std::make_shared<VirtualItems>();
    qItems->itemHeight = 56;
    qItems->gapY = 2;
    qItems->padding = Insets(8, 2, 8, 10);
    qItems->create = [] { return std::make_shared<QueueRow>(); };
    qItems->bind = [this](Widget& w, int i) {
        auto& row = static_cast<QueueRow&>(w);
        const auto& items = Ctl().queue.items();
        if (i < 0 || i >= (int)items.size()) return;
        const vw::Track* tr = Ctl().snap ? Ctl().snap->find(items[(size_t)i].id) : nullptr;
        row.setData(i, tr, i == Ctl().queue.current());
        row.onPlay = [](int p) { Ctl().playQueuePosition(p); };
        row.onRemove = [](int p) {
            Ctl().queue.remove(p);
            ++Ctl().queueSerial;
        };
        row.dragMove = [this](int from, float dy) { queueDrag(from, dy, false); };
        row.dragEnd = [this](int from, float dy) { queueDrag(from, dy, true); };
    };
    qScroll = std::make_shared<ScrollView>();
    qScroll->setContent(qItems);
    qScroll->a11y.role = Role::List;
    qScroll->a11y.name = L"Queue";
    lyItems = std::make_shared<VirtualItems>();
    lyItems->itemHeight = 48;
    lyItems->gapY = 0;
    lyItems->padding = Insets(8, 120, 8, 160);
    lyItems->create = [this] {
        auto r = std::make_shared<LyricRow>();
        r->onClick = [](int i) {
            auto& L = Ctl().lyrics;
            if (i >= 0 && i < (int)L.lines.size()) Ctl().seekTo(L.lines[(size_t)i].timeSec);
        };
        return r;
    };
    lyItems->bind = [this](Widget& w, int i) {
        auto& L = Ctl().lyrics;
        if (i < 0 || i >= (int)L.lines.size()) return;
        int active = L.activeIndex(Ctl().audio.position());
        static_cast<LyricRow&>(w).setLine(i, Wide(L.lines[(size_t)i].text), i == active);
    };
    lyScroll = std::make_shared<ScrollView>();
    lyScroll->setContent(lyItems);
    lyScroll->a11y.role = Role::List;
    lyScroll->a11y.name = L"Lyrics";
    TextStyle pl;
    pl.size = 17;
    pl.trim = false;
    plainLabel = std::make_shared<Label>(L"", pl, true);
    auto plainBox = std::make_shared<Stack>(true);
    plainBox->padding = Insets(20, 12, 20, 28);
    plainBox->cross = Align::Stretch;
    plainBox->add(plainLabel);
    plainScroll = std::make_shared<ScrollView>();
    plainScroll->setContent(plainBox);
    plainScroll->a11y.role = Role::Pane;
    plainScroll->a11y.name = L"Lyrics";
    TextStyle ln;
    ln.size = 15;
    ln.trim = false;
    ln.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    lyricsNone = std::make_shared<Label>(L"No lyrics for this song", ln, true);
    for (auto w : std::initializer_list<std::shared_ptr<Widget>>{tabQueue, tabLyrics, clear, panelTitle, qScroll,
                                                                 lyScroll, plainScroll, lyricsNone})
        panel->add(w);

    for (auto w : std::initializer_list<std::shared_ptr<Widget>>{
             prevCover, nextCover, cover,  title, sub,    pos,   seek,      dur,  shuffle, prev,     back5,    play,
             fwd5,      next,      repeat, addPl, slowed, heart, nightcore, mute, volume,  closeBtn, panelBtn, panel})
        addTo(w);
    panel->visible = false;
    accA = accB = Pal().primary;
    setTab(0);
}

void NowPlayingView::Impl::setTab(int t) {
    tab = t;
    tabQueue->filled = t == 0;
    tabLyrics->filled = t == 1;
    auto& L = Ctl().lyrics;
    bool lyr = t == 1;
    qScroll->visible = !lyr;
    clear->visible = !lyr;
    lyScroll->visible = lyr && L.has && L.synced;
    plainScroll->visible = lyr && L.has && !L.synced;
    lyricsNone->visible = lyr && !L.has;
    panelTitle->setText(lyr ? L"" : Wide("Queue  -  " + std::to_string(queueCount()) + " songs"));
    geomDirty = true;
    np.invalidateLayout();
    if (!lyr) {
        int cur = Ctl().queue.current();
        if (cur >= 0) qScroll->scrollTo((float)std::max(0, cur - 1) * 58.0f, false);
    }
    lastLine = -2;
}

void NowPlayingView::Impl::setPanel(bool on) {
    panelOpen = on;
    split.animateTo(on ? 1.0f : 0.0f, 380);
    panelBtn->setActive(on);
    panel->visible = on || split.value() > 0.001f;
    if (on) {
        updateQueue();
        setTab(Ctl().lyrics.has && tab == 1 ? 1 : 0);
    }
    geomDirty = true;
    np.invalidate();
}

void NowPlayingView::showPanel(bool on) {
    m->setPanel(on);
}
void NowPlayingView::openPanel(int tab) {
    open();
    m->setPanel(true);
    m->setTab(tab == 1 && Ctl().lyrics.has ? 1 : 0);
}

// ------------------------------------------------------------------------------------------------------------ geometry
void NowPlayingView::arrange(Rect r) {
    m_bounds = r;
    m_baseY = r.y;
    m_height = r.h;
    m->geomDirty = true;
    m->place();
    // keep the slide position
    setPosition(r.x, m_baseY + (1 - openness()) * m_height);
}

void NowPlayingView::Impl::place() {
    geomDirty = false;
    float W = np.m_bounds.w, H = np.m_bounds.h;
    if (W < 10 || H < 10) return;
    bool narrow = W < 1000;
    float t = narrow ? 0.0f : split.value();
    float colW = W / (1.0f + 1.15f * t);
    float padX = narrow ? 28.0f : 36.0f;
    float wArt = std::max(100.0f, colW - 2 * padX);

    float extra = std::clamp((H - 760.0f) * 0.12f, 0.0f, 52.0f);
    float artH = std::clamp(H - 366.0f - extra, 150.0f, 652.0f);
    float group = artH + 271.0f + extra;
    float y0 = std::max(60.0f, (H - group) / 2);
    artSlot = Rect{padX, y0, wArt, artH};

    // the carousel
    const float sideRatio = 0.70f, minGap = 36;
    float cap = std::min(artH - 12.0f, 640.0f);
    float withSides = std::min(cap, (wArt - 24 - 2 * minGap) / (1 + 2 * sideRatio));
    float plain = std::min(cap, wArt - 24);
    float s = std::round(std::max(120.0f, withSides + (plain - withSides) * t));
    float side = s * sideRatio;
    float nearest = s * 0.5f + side * 0.5f + minGap;
    float farthest = wArt * 0.5f - side * 0.5f - 12.0f;
    float dx = std::clamp(s * 0.5f + side * 0.5f + minGap + (wArt - s * (1 + 2 * sideRatio) - 2 * minGap) * 0.16f,
                          nearest, std::max(nearest, farthest));
    carS = s;
    carDx = dx;
    carSide = side;
    if (!split.moving()) loadCover();
    float cx = std::round(padX + wArt / 2), cy = std::round(y0 + artH / 2);
    side = std::round(side);
    dx = std::round(dx);
    cover->arrange(Rect{cx - s / 2, cy - s / 2, s, s});
    prevCover->arrange(Rect{cx - dx - side / 2, cy - side / 2, side, side});
    nextCover->arrange(Rect{cx + dx - side / 2, cy - side / 2, side, side});
    prevCover->visible = hasPrev && t < 0.99f;
    nextCover->visible = hasNext && t < 0.99f;

    // names, seek, transport, bottom row (centred in the column)
    float colCx = padX + wArt / 2;
    float y = y0 + artH + 38 + extra;  // room under the cover for its glow
    title->arrange(Rect{padX, y, wArt, 36});
    sub->arrange(Rect{padX, y + 38, wArt, 22});
    y += 58 + 12;
    float sw = std::min(780.0f, wArt), sx = colCx - sw / 2;
    pos->arrange(Rect{sx, y + 7, 40, 16});
    seek->arrange(Rect{sx + 48, y + 3, std::max(40.0f, sw - 96), 24});
    dur->arrange(Rect{sx + sw - 40, y + 7, 40, 16});
    y += 30 + 8;
    float tw = std::min(560.0f, wArt);
    float cell = (tw - 68) / 6;
    float tx = colCx - tw / 2;
    struct B {
        std::shared_ptr<IconButton> w;
        float size;
    };
    B row[] = {{shuffle, 44}, {prev, 48}, {back5, 44}, {play, 68}, {fwd5, 44}, {next, 48}, {repeat, 44}};
    float xs[] = {tx + cell / 2,
                  tx + cell * 1.5f,
                  tx + cell * 2.5f,
                  tx + cell * 3 + 34,
                  tx + cell * 3 + 68 + cell / 2,
                  tx + cell * 4 + 68 + cell / 2,
                  tx + cell * 5 + 68 + cell / 2};
    for (int i = 0; i < 7; ++i)
        row[i].w->arrange(Rect{xs[i] - row[i].size / 2, y + (68 - row[i].size) / 2, row[i].size, row[i].size});
    y += 68 + 15;
    // the bottom row sits on the same columns as the transport row above it: add under shuffle, slowed / heart /
    // nightcore under back 5 s / play / forward 5 s, mute + volume ending at the repeat button's right edge; every icon
    // centred on one line
    float yc = y + 23;
    auto put = [&](Widget& w, float cx, float size) { w.arrange(Rect{cx - size / 2, yc - size / 2, size, size}); };
    put(*addPl, xs[0], 44);
    put(*slowed, xs[2], 40);
    put(*heart, xs[3], 46);
    put(*nightcore, xs[4], 40);
    float vr = xs[6] + 22;
    volume->arrange(Rect{vr - 96, yc - 12, 96, 24});
    put(*mute, vr - 96 - 22, 40);

    closeBtn->arrange(Rect{20, 14, 48, 48});
    panelBtn->arrange(Rect{W - 24 - 44, 16, 44, 44});

    // the panel: to the right of the column (or over the covers when the window is narrow)
    if (narrow)
        panelRect = Rect{16, 70, W - 32, std::max(120.0f, y0 + artH + extra + 10 - 70)};
    else
        panelRect = Rect{colW, 64, std::max(200.0f, W * 1.15f / 2.15f - 32), H - 64 - 18};
    panel->arrange(panelRect);
    float pw = panelRect.w, ph = panelRect.h;
    tabQueue->arrange(Rect{16, 12, tabQueue->desired(Size{200, 40}).w, 40});
    tabLyrics->arrange(Rect{16 + tabQueue->bounds().w + 8, 12, tabLyrics->desired(Size{200, 40}).w, 40});
    clear->arrange(Rect{pw - 16 - clear->desired(Size{300, 40}).w, 12, clear->desired(Size{300, 40}).w, 40});
    panelTitle->arrange(Rect{20, 62, pw - 40, 20});
    Rect body{4, 88, pw - 8, std::max(40.0f, ph - 88 - 6)};
    qScroll->arrange(body);
    lyScroll->arrange(body);
    plainScroll->arrange(body);
    lyricsNone->arrange(Rect{16, body.y + body.h / 2 - 12, pw - 32, 24});
}

// -------------------------------------------------------------------------------------------- following the controller
void NowPlayingView::Impl::sideCover(bool prevSide) {
    auto& c = Ctl();
    const auto& items = c.queue.items();
    int cur = c.queue.current(), n = (int)items.size();
    int side = cur + (prevSide ? -1 : 1);  // queue index of the neighbouring song
    if ((side < 0 || side >= n) && n > 1 && c.queue.repeat() == vw::RepeatMode::All) side = prevSide ? n - 1 : 0;
    auto img = prevSide ? prevCover : nextCover;
    bool ok = cur >= 0 && side >= 0 && side < n && side != cur && c.snap;
    const vw::Track* t = ok ? c.snap->find(items[(size_t)side].id) : nullptr;
    (prevSide ? hasPrev : hasNext) = t != nullptr;
    img->setBitmap(nullptr);
    img->noArt = false;
    if (!t) return;
    ItemData d;
    FillCover(d, *t, 300);
    img->noArt = d.imageKey.empty();
    if (d.imageKey.empty()) return;
    std::weak_ptr<ImageView> wk = img;
    std::string key = d.imageKey;
    if (auto b = H()->images().peek(key))
        img->setBitmap(b);
    else
        H()->images().request(key, d.imageLoader, [wk, key]() {
            if (auto v = wk.lock()) v->setBitmap(H()->images().peek(key));
        });
}

void NowPlayingView::Impl::updateTrack() {
    auto& c = Ctl();
    if (!c.hasCur) {
        title->setTextNoLayout(L"Nothing playing");
        sub->setTextNoLayout(L"");
        cover->setBitmap(nullptr);
        cover->noArt = false;
        setAccent(Pal().primary);
    } else {
        title->setTextNoLayout(Wide(c.cur.title));
        sub->setTextNoLayout(Wide(c.cur.artist + (c.cur.album.empty() ? "" : "  -  " + c.cur.album)));
        coverKey.clear();
        cover->noArt = !c.cur.cover.valid();
        cover->setBitmap(nullptr);
        coverPx = 0;
        accentSet = false;
        loadCover();
        if (c.cur.id !=
            shownId) {  // a different song: the cover slides in (not when the view merely re-reads the same song)
            shownId = c.cur.id;
            slideDir = 1;
            slide.set(0);
            slide.animateTo(1, 320);
        }
    }
    sideCover(true);
    sideCover(false);
    geomDirty = true;
    np.invalidateLayout();
}

void NowPlayingView::Impl::loadCover() {
    auto& c = Ctl();
    if (!c.hasCur) return;
    int px = wantPx();
    if (px == coverPx) return;
    coverPx = px;
    ItemData d;
    FillCover(d, c.cur, px);
    coverKey = d.imageKey;
    uint64_t tk = ++token;
    if (d.imageKey.empty()) {
        setAccent(Pal().primary);
        return;
    }
    auto apply = [this, tk, key = d.imageKey]() {
        if (tk != token) return;
        cover->setBitmap(H()->images().peek(key));
        float rgb[3];
        if (!accentSet && H()->images().accent(key, rgb)) {
            accentSet = true;
            setAccent(Color{std::clamp(rgb[0] * 1.15f, 0.0f, 1.0f), std::clamp(rgb[1] * 1.15f, 0.0f, 1.0f),
                            std::clamp(rgb[2] * 1.15f, 0.0f, 1.0f), 1});
        }
        np.invalidate();
    };
    if (H()->images().peek(d.imageKey))
        apply();
    else
        H()->images().request(d.imageKey, d.imageLoader, apply);
}

void NowPlayingView::Impl::updateQueue() {
    qItems->setCount(queueCount());
    qItems->rebind();
    qScroll->scrollTo(qScroll->offset(), false);
    if (tab == 0) panelTitle->setText(Wide("Queue  -  " + std::to_string(queueCount()) + " songs"));
}

void NowPlayingView::Impl::updateLyrics(double posSec) {
    auto& L = Ctl().lyrics;
    bool has = L.has;
    if (has != lastLyrics) {
        lastLyrics = has;
        tabLyrics->visible = has;
        if (!has && tab == 1)
            setTab(0);
        else
            setTab(tab);
    }
    if (!(panelOpen && tab == 1)) return;
    if (L.synced) {
        int active = L.activeIndex(posSec);
        if (active != lastLine) {
            lastLine = active;
            lyItems->rebind();
            if (active >= 0)
                lyScroll->scrollTo(std::max(0.0f, (float)active * 48.0f + 120.0f - lyScroll->bounds().h / 2 + 24),
                                   true);
        }
    }
}

void NowPlayingView::tick() {
    auto& c = Ctl();
    auto& im = *m;
    if (c.trackSerial != im.seenTrack) {
        im.seenTrack = c.trackSerial;
        im.updateTrack();
        im.plainLabel->setText(Wide(c.lyrics.plain));
        im.lyItems->setCount((int)c.lyrics.lines.size());
        im.lastLyrics = !c.lyrics.has;
        im.lastLine = -2;
    }
    if (c.queueSerial != im.seenQueue) {
        im.seenQueue = c.queueSerial;
        im.updateQueue();
        im.sideCover(true);
        im.sideCover(false);
        im.geomDirty = true;
    }
    if (c.userSerial != im.seenUser) {
        im.seenUser = c.userSerial;
        if (im.panelOpen) im.qItems->rebind();
    }
    im.ensureGlow();  // built while closed: the first open must not pay for the blurs
    if (!(openness() > 0.001f)) return;
    bool playing = c.audio.playing();
    if (playing != im.lastPlaying) {
        im.lastPlaying = playing;
        im.play->setPlaying(playing, im.ready);
        im.play->a11y.name = playing ? L"Pause" : L"Play";
        im.glowPlay.animateTo(playing ? 1.0f : 0.0f, 500);
    }
    bool shuf = c.queue.shuffle();
    if (shuf != im.lastShuffle) {
        im.lastShuffle = shuf;
        im.shuffle->setActive(shuf);
        if (im.ready) im.shuffle->play(IconButton::Fx::Flip);
    }
    int rep = (int)c.queue.repeat();
    if (rep != im.lastRepeat) {
        im.lastRepeat = rep;
        im.repeat->setActive(rep != 0);
        im.repeat->setBadge(rep == 2 ? L"1" : L"");
        if (im.ready) im.repeat->play(IconButton::Fx::Bump);
    }
    bool fav = c.hasCur && c.user.isFavourite(c.cur.id);
    if (fav != im.lastFav) {
        im.lastFav = fav;
        im.heart->setGlyph(fav ? mat::Favorite : mat::FavoriteBorder);
        im.heart->setActive(fav);
        if (im.ready && fav) im.heart->play(IconButton::Fx::Pop);
    }
    bool muted = c.muted();
    if (muted != im.lastMuted) {
        im.lastMuted = muted;
        im.mute->setGlyph(muted ? L"\xE74F" : L"\xE767");
    }
    float vol = muted ? 0.0f : c.audio.volume();
    if (vol != im.lastVol) {
        im.lastVol = vol;
        im.volume->setValue(vol);
    }
    float sp = c.audio.speed();
    if (sp != im.lastSpeed) {
        im.lastSpeed = sp;
        im.slowed->setActive(std::abs(sp - 0.85f) < 0.01f);
        im.nightcore->setActive(std::abs(sp - 1.25f) < 0.01f);
        if (im.ready) {
            if (std::abs(sp - 0.85f) < 0.01f) im.slowed->play(IconButton::Fx::Bump);
            if (std::abs(sp - 1.25f) < 0.01f) im.nightcore->play(IconButton::Fx::Bump);
        }
    }
    double posSec = c.audio.position(), d = c.audio.duration();
    if (!im.seek->dragging()) {
        float v = d > 0 ? (float)(posSec / d) : 0.0f;
        if (std::fabs(v - im.seek->value()) > 0.0004f) im.seek->setValue(v);
        int sec = (int)posSec;
        if (sec != im.lastSec) {
            im.lastSec = sec;
            im.pos->setTextNoLayout(Wide(vw::FormatDuration(posSec)));
        }
    }
    int di = (int)d;
    if (di != im.lastDur) {
        im.lastDur = di;
        im.dur->setTextNoLayout(Wide(vw::FormatDuration(d)));
    }
    im.updateLyrics(posSec);
    im.ready = true;
    im.ensureGlow();
    invalidate();
}

void NowPlayingView::Impl::ensureGlow() {
    Gfx& g = H()->gfx();
    if (glow.wide && glow.tight && glow.gen == g.generation()) return;
    glow.gen = g.generation();
    glow.wide = MakeMask(g, 60.0f);
    glow.tight = MakeMask(g, 18.0f);
}

// ------------------------------------------------------------------------------------------ opening, closing, dragging
void NowPlayingView::open() {
    if (m_wantOpen) return;
    m_wantOpen = true;
    visible = true;
    m->ready = false;  // the first tick after opening syncs the buttons without playing their effects
    m_open.animateTo(1, 320);
    invalidateLayout();
}
void NowPlayingView::close() {
    m_wantOpen = false;
    m_open.animateTo(0, 280);
    invalidate();
}
void NowPlayingView::beginDrag() {
    m_dragging = true;
    m_dragOpen = openness();
    visible = true;
    m->ready = false;
    tick();
    invalidate();
}
void NowPlayingView::dragTo(float o) {
    m_dragOpen = std::clamp(o, 0.0f, 1.0f);
    invalidate();
}
void NowPlayingView::endDrag(float speedUp) {
    float o = m_dragOpen;
    m_dragging = false;
    m_open.set(o);
    bool wasOpen = m_wantOpen;
    bool open = wasOpen ? !(o < 0.7f || speedUp < -700.0f) : (o > 0.3f || speedUp > 700.0f);
    m_wantOpen = open;
    m_open.animateTo(open ? 1.0f : 0.0f, 260);
    invalidate();
}

bool NowPlayingView::pointer(const PointerEvent& e) {
    // pulling the player down from anywhere that is not a control or the side panel
    float nowT = (float)NowMs();
    if (e.type == PointerEvent::Down && e.button == 1) {
        if (m->panel->visible && m->panelRect.contains(e.pos)) return false;
        m_pressed = true;
        m_pulling = false;
        m_pressY = m_lastY = toWindow(e.pos).y;
        m_speed = 0;
        m_lastT = nowT;
        H()->capture(this);
        return true;
    }
    if (e.type == PointerEvent::Move && m_pressed) {
        float y = toWindow(e.pos).y;
        if (!m_pulling && y - m_pressY > 10) {
            m_pulling = true;
            beginDrag();
            m_dragOpen = 1;
        }
        if (!m_pulling) return true;
        double dt = (nowT - m_lastT) / 1000.0;
        if (dt > 0.004) {
            m_speed = 0.6f * m_speed + 0.4f * (float)((y - m_lastY) / dt);
            m_lastY = y;
            m_lastT = nowT;
        }
        dragTo(1.0f - (y - m_pressY) / std::max(100.0f, m_height));
        return true;
    }
    if (e.type == PointerEvent::Up && m_pressed) {
        bool was = m_pulling;
        m_pressed = false;
        m_pulling = false;
        H()->capture(nullptr);
        if (was) endDrag(-m_speed);
        return true;
    }
    return m_pressed;
}

bool NowPlayingView::key(const KeyEvent& e) {
    if (e.vk == VK_ESCAPE) {
        close();
        return true;
    }
    return false;
}

void NowPlayingView::Impl::queueDrag(int from, float dy, bool drop) {
    int count = queueCount();
    int to = std::clamp(from + (int)std::lround(dy / 58.0f), 0, std::max(0, count - 1));
    for (int i = 0; i < count; ++i)
        if (auto* w = qItems->realized(i)) static_cast<QueueRow*>(w)->setMark(0);
    if (!drop) {
        if (to != from)
            if (auto* w = qItems->realized(to)) static_cast<QueueRow*>(w)->setMark(to > from ? 1 : -1);
        return;
    }
    if (to != from) {
        Ctl().queue.move(from, to);
        ++Ctl().queueSerial;
    } else
        qItems->rebind();
}

// ------------------------------------------------------------------------------------------------------------ painting
void NowPlayingView::paint(Painter& p) {
    float o = openness();
    visible = o > 0.001f || m_dragging || m_wantOpen;
    if (!visible) return;
    if (m_open.moving()) invalidate();
    auto& im = *m;
    // follow the slide: the view sits below the title bar and rises from the bottom edge
    setPosition(m_bounds.x, m_baseY + (1 - o) * m_height);
    if (im.geomDirty || im.split.moving()) im.place();
    im.panel->visible = im.panelOpen || im.split.value() > 0.001f;

    // background
    p.save();
    p.fillRect(localBounds(), Pal().bg);

    // the glow behind the cover
    float k = 0.5f - 0.5f * std::cos((float)(FrameTimeMs() * 0.001 / 1.4 * 3.14159265));
    float amp = im.glowPlay.value();
    float kk = k * amp;
    float light = Pal().dark ? 1.0f : 1.3f;
    Color acc = im.accent();
    g_npAccent = acc;
    for (auto* b : {im.play.get(), im.shuffle.get(), im.repeat.get(), im.heart.get(), im.slowed.get(),
                    im.nightcore.get(), im.panelBtn.get()})
        b->setTint(acc);
    im.seek->fill = acc;
    im.volume->fill = acc;
    if (im.glow.wide && im.cover->bounds().w > 20) {
        Rect cb = im.cover->bounds();
        float f = cb.w / GlowMasks::kCover, full = GlowMasks::kSize * f;
        float cx = cb.x + cb.w / 2, cy = cb.y + cb.h / 2;
        float slide = im.slide.value();
        Rect mr{cx - full / 2, cy - full / 2, full, full};
        p.maskFill(im.glow.wide.Get(), mr,
                   WithAlpha(acc, std::min(1.0f, (0.34f + 0.38f * kk) * light) * (0.3f + 0.7f * slide)));
        p.maskFill(im.glow.tight.Get(), mr,
                   WithAlpha(acc, std::min(1.0f, (0.38f + 0.24f * kk) * light) * (0.3f + 0.7f * slide)));
    }
    // children: side covers dimmed, the main cover sliding in, everything else normally
    float t = m_bounds.w < 1000 ? 0.0f : im.split.value();
    for (auto& kid : m_kids) {
        if (!kid->visible) continue;
        Widget* w = kid.get();
        p.save();
        p.translate(w->bounds().x, w->bounds().y);
        bool side = w == im.prevCover.get() || w == im.nextCover.get();
        if (side) {
            p.pushOpacity(0.55f * (1 - t));
            w->paint(p);
            p.popOpacity();
        } else if (w == im.cover.get() && im.slide.value() < 0.999f) {
            float e = im.slide.value();
            p.translate(im.slideDir * 70.0f * (1 - e), 0);
            p.pushOpacity(0.2f + 0.8f * e);
            w->paint(p);
            p.popOpacity();
        } else if (w == im.panel.get()) {
            float a = im.split.value();
            p.fillRound(w->localBounds(), 22, Pal().container);
            p.pushClip(w->localBounds());
            if (a < 0.999f) p.pushOpacity(std::clamp((a - 0.15f) / 0.85f, 0.0f, 1.0f));
            w->paint(p);
            if (a < 0.999f) p.popOpacity();
            p.popClip();
        } else
            w->paint(p);
        p.restore();
    }
    p.restore();
    if (Ctl().audio.playing() || im.glowPlay.moving() || im.split.moving() || im.slide.moving() || im.accT.moving())
        invalidate();
}

}  // namespace cr
