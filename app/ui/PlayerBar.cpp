#include "ui/PlayerBar.h"

#include "core/App.h"
#include "ui/Icons.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

PlayerBar::PlayerBar() {
    a11y.role = Role::Pane;
    a11y.name = L"Player";
    m_cover = std::make_shared<ImageView>(12.0f);
    m_cover->placeholder = mat::MusicNote;
    TextStyle t;
    t.size = 14.5f;
    t.weight = 650;
    TextStyle s;
    s.size = 12.5f;
    TextStyle tm;
    tm.size = 12;
    tm.trim = false;
    m_title = std::make_shared<Label>(L"Nothing playing", t);
    m_artist = std::make_shared<Label>(L"Pick a song to start", s, true);
    m_pos = std::make_shared<Label>(L"0:00", tm, true);
    m_dur = std::make_shared<Label>(L"0:00", tm, true);
    TextStyle right = tm;
    right.align = DWRITE_TEXT_ALIGNMENT_TRAILING;
    m_pos->style = right;

    m_expand = std::make_shared<IconButton>(mat::OpenInFull, 13.0f, 26.0f, [this] {
        if (onExpand) onExpand();
    });
    m_expand->a11y.name = L"Open the full-screen player";
    m_expand->tooltip = L"Now Playing";
    auto speedToggle = [](float v) {
        bool on = std::abs(Ctl().audio.speed() - v) < 0.01f;
        float to = on ? 1.0f : v;
        Ctl().audio.setSpeed(to);
        Ctl().audio.setPitch(to);
        Ctl().user.settings.speed = to;
        Ctl().user.settings.pitch = to;
        Ctl().user.markDirty();
    };
    m_slow = std::make_shared<IconButton>(mat::Bedtime, 20.0f, 36.0f, [speedToggle] { speedToggle(0.85f); });
    m_slow->a11y.name = L"Slowed (0.85x)";
    m_slow->tooltip = L"Slowed (0.85x)";
    m_fast = std::make_shared<IconButton>(mat::Bolt, 20.0f, 36.0f, [speedToggle] { speedToggle(1.25f); });
    m_fast->a11y.name = L"Nightcore (1.25x)";
    m_fast->tooltip = L"Nightcore (1.25x)";
    m_shuffle =
        std::make_shared<IconButton>(mat::Shuffle, 22.0f, 40.0f, [] { Ctl().setShuffle(!Ctl().queue.shuffle()); });
    m_shuffle->a11y.name = L"Shuffle";
    m_shuffle->tooltip = L"Shuffle";
    m_prev = std::make_shared<IconButton>(mat::SkipPrevious, 28.0f, 44.0f, [] { Ctl().prevTrack(); });
    m_prev->bumpOnClick();
    m_prev->a11y.name = L"Previous";
    m_prev->tooltip = L"Previous";
    m_play = std::make_shared<IconButton>(
        mat::Play, 22.0f, 50.0f,
        [this] {
            Ctl().togglePlay();
            m_play->setPlaying(Ctl().audio.playing());
        },
        true);
    m_play->enableMorph(false);
    m_play->a11y.name = L"Play";
    m_play->tooltip = L"Play / Pause";
    m_next = std::make_shared<IconButton>(mat::SkipNext, 28.0f, 44.0f, [] { Ctl().nextTrack(); });
    m_next->bumpOnClick();
    m_next->a11y.name = L"Next";
    m_next->tooltip = L"Next";
    m_repeat = std::make_shared<IconButton>(mat::Repeat, 22.0f, 40.0f, [] { Ctl().cycleRepeat(); });
    m_repeat->a11y.name = L"Repeat";
    m_repeat->tooltip = L"Repeat";
    m_heart = std::make_shared<IconButton>(mat::FavoriteBorder, 22.0f, 40.0f, [] {
        if (Ctl().hasCur) Ctl().toggleFavourite(Ctl().cur.id);
    });
    m_heart->a11y.name = L"Favourite";
    m_heart->tooltip = L"Favourite";
    m_lyrics = std::make_shared<IconButton>(mat::Lyrics, 22.0f, 40.0f, [this] {
        if (onOpenPanel) onOpenPanel(1);
    });
    m_lyrics->a11y.name = L"Lyrics";
    m_lyrics->tooltip = L"Lyrics";
    m_queue = std::make_shared<IconButton>(mat::QueueMusic, 22.0f, 40.0f, [this] {
        if (onOpenPanel) onOpenPanel(Ctl().lyrics.has ? 1 : 0);
    });
    m_queue->a11y.name = L"Queue";
    m_queue->tooltip = L"Queue";
    m_mute = std::make_shared<IconButton>(
        L"\xE767", 20.0f, 40.0f, [] { Ctl().setMuted(!Ctl().muted()); }, false, L"Segoe Fluent Icons");
    m_mute->a11y.name = L"Mute";
    m_mute->tooltip = L"Mute";

    m_seek = std::make_shared<Slider>();
    m_seek->a11y.name = L"Seek";
    m_seek->onChange = [this](float v, bool final) {
        double dur = Ctl().audio.duration();
        if (final)
            Ctl().seekTo(v * dur);
        else
            m_pos->setTextNoLayout(Wide(vw::FormatDuration(v * dur)));
    };
    m_volume = std::make_shared<Slider>();
    m_volume->a11y.name = L"Volume";
    m_volume->setValue(0.85f);
    m_volume->onChange = [](float v, bool) { Ctl().setVolume(v); };

    for (auto w : std::initializer_list<std::shared_ptr<Widget>>{
             m_cover, m_title, m_artist, m_expand, m_slow, m_fast, m_shuffle, m_prev, m_play, m_next, m_repeat, m_pos,
             m_seek, m_dur, m_heart, m_lyrics, m_queue, m_mute, m_volume})
        add(w);
    m_lyrics->visible = false;  // shown only for songs with lyrics: its slot opens and closes
    m_lyricsSlot.set(0);
}

void PlayerBar::arrange(Rect r) {
    m_bounds = r;
    const float pad = 16;
    float leftW = std::clamp(r.w * 0.27f, 220.0f, 380.0f);
    float rightW = std::clamp(r.w * 0.24f, 220.0f, 340.0f);
    float cx0 = pad + leftW + 12, cx1 = r.w - pad - rightW - 12;
    float cw = std::max(200.0f, cx1 - cx0);
    // left: cover + text
    m_cover->arrange(Rect{pad, 15, 62, 62});
    float tx = pad + 62 + 14, tw = std::max(40.0f, leftW - 62 - 14);
    m_title->arrange(Rect{tx, 24, tw, 20});
    TextStyle s;
    s.size = 12.5f;
    float aw =
        std::min(tw - 28, std::ceil(H()->text().measure(m_artist->text(), s, tw).widthIncludingTrailingWhitespace));
    m_artist->arrange(Rect{tx, 46, std::max(20.0f, aw), 18});
    m_expand->arrange(Rect{tx + std::max(20.0f, aw) + 4, 42, 26, 26});
    // centre: transport row, then the seek bar
    float bx = cx0 + cw / 2;
    float gap = 8;
    struct B {
        std::shared_ptr<IconButton> w;
        float s;
    };
    B row[] = {{m_slow, 36}, {m_shuffle, 40}, {m_prev, 44}, {m_play, 50}, {m_next, 44}, {m_repeat, 40}, {m_fast, 36}};
    float total = 0;
    for (auto& b : row)
        total += b.s;
    total += gap * 6;
    float x = bx - total / 2;
    for (auto& b : row) {
        b.w->arrange(Rect{x, 6 + (56 - b.s) / 2, b.s, b.s});
        x += b.s + gap;
    }
    float sw = std::min(cw, 640.0f), sx = bx - sw / 2;
    m_pos->arrange(Rect{sx, 66, 44, 16});
    m_seek->arrange(Rect{sx + 52, 62, std::max(40.0f, sw - 104), 24});
    m_dur->arrange(Rect{sx + sw - 44, 66, 44, 16});
    for (auto& k : m_kids) {  // everything but the right cluster (laid out by layoutRight) moves down by kShift
        if (k == m_volume || k == m_mute || k == m_queue || k == m_heart || k == m_lyrics) continue;
        k->setPosition(k->bounds().x, k->bounds().y + kShift);
    }
    layoutRight();
}

// right cluster: [lyrics] heart  queue  mute  volume. The lyrics slot opens / closes, the heart slides with it.
void PlayerBar::layoutRight() {
    float rx = m_bounds.w - 16;
    m_volume->arrange(Rect{rx - 104, 34 + kShift, 104, 24});
    rx -= 104 + 4;
    for (auto* b : {m_mute.get(), m_queue.get(), m_heart.get()}) {
        rx -= 40;
        b->arrange(Rect{rx, 26 + kShift, 40, 40});
    }
    float slot = m_lyricsSlot.value();
    m_lyrics->visible = slot > 0.002f;
    if (m_lyrics->visible) {
        rx -= 40 * slot;
        m_lyrics->arrange(Rect{rx, 26 + kShift, 40, 40});
        m_lyrics->setPresence(slot);
    }
}

void PlayerBar::paint(Painter& p) {
    // the controls take the cover's colour when the setting is on (or the theme's own accent when it is off)
    {
        Color c{-1, 0, 0, 1};
        bool moving = false;
        if (Ctl().user.settings.barArtColors && Ctl().hasCur && PlayerArtColor(c, moving)) {
            if (moving) invalidate();
        } else
            c = Color{-1, 0, 0, 1};
        for (auto* b : {m_play.get(), m_shuffle.get(), m_repeat.get(), m_heart.get(), m_slow.get(), m_fast.get()})
            b->setTint(c);
        m_seek->fill = c;
        m_volume->fill = c;
    }
    if (m_lyricsSlot.moving()) {
        layoutRight();
        invalidate();
    }
    p.fillRect(localBounds(), Pal().surface);
    p.fillRect(Rect{0, 0, m_bounds.w, 1}, WithAlpha(Pal().outlineVar, 0.5f));
    paintChildren(p);
}

void PlayerBar::updateTrack() {
    auto& c = Ctl();
    if (!c.hasCur) {
        m_title->setTextNoLayout(L"Nothing playing");
        m_artist->setTextNoLayout(L"Pick a song to start");
        m_cover->setBitmap(nullptr);
        m_cover->noArt = false;
        m_expand->visible = false;
    } else {
        m_title->setTextNoLayout(Wide(c.cur.title));
        m_artist->setText(Wide(c.cur.artist + (c.cur.album.empty() ? "" : "  -  " + c.cur.album)));
        m_expand->visible = true;
        m_cover->setBitmap(nullptr);
        uint64_t token = ++m_coverToken;
        ItemData d;
        FillCover(d, c.cur, 128);
        m_cover->noArt = d.imageKey.empty();
        if (!d.imageKey.empty()) {
            std::weak_ptr<ImageView> wk = m_cover;
            std::string key = d.imageKey;
            if (auto b = H()->images().peek(key))
                m_cover->setBitmap(b);
            else
                H()->images().request(key, d.imageLoader, [wk, key, token, this]() {
                    if (token != m_coverToken) return;
                    if (auto v = wk.lock()) v->setBitmap(H()->images().peek(key));
                });
        }
    }
    invalidateLayout();
}

bool PlayerBar::pointer(const PointerEvent& e) {
    float y = toWindow(e.pos).y;
    double now = NowMs();
    if (e.type == PointerEvent::Down && e.button == 1) {
        m_pressed = true;
        m_pulling = false;
        m_pressY = m_lastY = y;
        m_speed = 0;
        m_lastT = now;
        H()->capture(this);
        return true;
    }
    if (e.type == PointerEvent::Move && m_pressed) {
        if (!m_pulling && m_pressY - y > 8) {
            m_pulling = true;
            if (onDragBegin) onDragBegin();
        }
        if (!m_pulling) return true;
        double dt = (now - m_lastT) / 1000.0;
        if (dt > 0.004) {
            m_speed = 0.6f * m_speed + 0.4f * (float)((m_lastY - y) / dt);
            m_lastY = y;
            m_lastT = now;
        }
        if (onDragBy) onDragBy(m_pressY - y);
        return true;
    }
    if (e.type == PointerEvent::Up && m_pressed) {
        bool was = m_pulling;
        m_pressed = m_pulling = false;
        H()->capture(nullptr);
        if (was) {
            if (onDragEnd) onDragEnd(m_speed);
        } else if (e.pos.y >= 0 && e.pos.y < m_bounds.h && Ctl().hasCur && onExpand)
            onExpand();  // a plain click on the bar opens the full player
        return true;
    }
    return m_pressed;
}

void PlayerBar::tick() {
    auto& c = Ctl();
    bool dirty = false;
    if (m_seenTrack != c.trackSerial || m_lastHas != c.hasCur) {
        m_seenTrack = c.trackSerial;
        m_lastHas = c.hasCur;
        updateTrack();
        m_lastDur = -1;
        m_lastSec = -1;
        dirty = true;
    }
    bool playing = c.audio.playing();
    if (playing != m_lastPlaying) {
        m_lastPlaying = playing;
        m_play->setPlaying(playing, m_ready);
        m_play->a11y.name = playing ? L"Pause" : L"Play";
        dirty = true;
    }
    bool shuf = c.queue.shuffle();
    if (shuf != m_lastShuffle) {
        m_lastShuffle = shuf;
        m_shuffle->setActive(shuf);
        if (m_ready) m_shuffle->play(IconButton::Fx::Flip);
        dirty = true;
    }
    int rep = (int)c.queue.repeat();
    if (rep != m_lastRepeat) {
        m_lastRepeat = rep;
        m_repeat->setActive(rep != 0);
        m_repeat->setBadge(rep == 2 ? L"1" : L"");
        if (m_ready) m_repeat->play(IconButton::Fx::Bump);
        m_repeat->a11y.name = rep == 0 ? L"Repeat off" : rep == 1 ? L"Repeat all" : L"Repeat one";
        dirty = true;
    }
    bool fav = c.hasCur && c.user.isFavourite(c.cur.id);
    if (fav != m_lastFav || m_seenUser != c.userSerial) {
        m_seenUser = c.userSerial;
        m_lastFav = fav;
        m_heart->setGlyph(fav ? mat::Favorite : mat::FavoriteBorder);
        m_heart->setActive(fav);
        if (m_ready && fav) m_heart->play(IconButton::Fx::Pop);
        dirty = true;
    }
    bool muted = c.muted();
    if (muted != m_lastMuted) {
        m_lastMuted = muted;
        m_mute->setGlyph(muted ? L"\xE74F" : L"\xE767");
        dirty = true;
    }
    float vol = muted ? 0.0f : c.audio.volume();
    if (vol != m_lastVol) {
        m_lastVol = vol;
        m_volume->setValue(vol);
        dirty = true;
    }
    float sp = c.audio.speed();
    if (sp != m_lastSpeed) {
        m_lastSpeed = sp;
        bool slow = std::abs(sp - 0.85f) < 0.01f, fast = std::abs(sp - 1.25f) < 0.01f;
        m_slow->setActive(slow);
        m_fast->setActive(fast);
        if (m_ready) {
            if (slow) m_slow->play(IconButton::Fx::Bump);
            if (fast) m_fast->play(IconButton::Fx::Bump);
        }
        dirty = true;
    }
    bool lyr = c.hasCur && c.lyrics.has;
    if (lyr != m_lastLyrics) {
        m_lastLyrics = lyr;
        m_lyricsSlot.animateTo(lyr ? 1.0f : 0.0f, 260);
        dirty = true;
    }
    m_ready = true;
    double pos = c.audio.position(), dur = c.audio.duration();
    if (!m_seek->dragging()) {
        float v = dur > 0 ? (float)(pos / dur) : 0.0f;
        if (std::fabs(v - m_seek->value()) > 0.0004f) {
            m_seek->setValue(v);
            dirty = true;
        }
        int sec = (int)pos;
        if (sec != m_lastSec) {
            m_lastSec = sec;
            m_pos->setTextNoLayout(Wide(vw::FormatDuration(pos)));
            dirty = true;
        }
    }
    int d = (int)dur;
    if (d != m_lastDur) {
        m_lastDur = d;
        m_dur->setTextNoLayout(Wide(vw::FormatDuration(dur)));
        dirty = true;
    }
    if (dirty) invalidate();
}

}  // namespace cr
