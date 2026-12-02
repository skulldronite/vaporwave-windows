#include "core/App.h"
#include "ui/Icons.h"
#include "ui/MatIcons.h"
#include "ui/NowPlaying.h"
#include "ui/PlayerBar.h"
#include "util/Text.h"

#include <algorithm>

namespace cr {

void PlayerBar::updateTrack() {
    auto const& c = Ctl();
    for (auto* button : {m_prev.get(), m_next.get(), m_heart.get()})
        button->setEnabled(c.hasCur);
    m_seek->setEnabled(c.hasCur);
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
        uint64_t const token = ++m_coverToken;
        ItemData d;
        FillCover(d, c.cur, 128);
        m_cover->noArt = d.imageKey.empty();
        if (!d.imageKey.empty()) {
            std::weak_ptr<ImageView> const wk = m_cover;
            std::string const key = d.imageKey;
            if (auto const b = H()->images().peek(key))
                m_cover->setBitmap(b);
            else
                H()->images().request(key, d.imageLoader, [wk, key = key, token, this]() {
                    if (token != m_coverToken) return;
                    if (auto const v = wk.lock()) v->setBitmap(H()->images().peek(key));
                });
        }
    }
    invalidateLayout();
}

void PlayerBar::tick() {
    auto const& c = Ctl();
    bool dirty = false;
    if (m_seenTrack != c.trackSerial || m_lastHas != c.hasCur) {
        m_seenTrack = c.trackSerial;
        m_lastHas = c.hasCur;
        updateTrack();
        m_lastDur = -1;
        m_lastSec = -1;
        dirty = true;
    }
    bool const playing = c.audio.playing();
    if (playing != m_lastPlaying) {
        m_lastPlaying = playing;
        m_play->setPlaying(playing, m_ready);
        m_play->a11y.name = playing ? L"Pause" : L"Play";
        dirty = true;
    }
    bool const shuf = c.queue.shuffle();
    if (shuf != m_lastShuffle) {
        m_lastShuffle = shuf;
        m_shuffle->setActive(shuf);
        if (m_ready) m_shuffle->play(IconButton::Fx::Flip);
        dirty = true;
    }
    int const rep = static_cast<int>(c.queue.repeat());
    if (rep != m_lastRepeat) {
        m_lastRepeat = rep;
        m_repeat->setActive(rep != 0);
        m_repeat->setBadge(rep == 2 ? L"1" : L"");
        if (m_ready) m_repeat->play(IconButton::Fx::Bump);
        if (rep == 0)
            m_repeat->a11y.name = L"Repeat off";
        else if (rep == 1)
            m_repeat->a11y.name = L"Repeat all";
        else
            m_repeat->a11y.name = L"Repeat one";
        dirty = true;
    }
    bool const fav = c.hasCur && c.user.isFavourite(c.cur.id);
    if (fav != m_lastFav || m_seenUser != c.userSerial) {
        m_seenUser = c.userSerial;
        m_lastFav = fav;
        m_heart->setGlyph(fav ? mat::Favorite : mat::FavoriteBorder);
        m_heart->setActive(fav);
        if (m_ready && fav) m_heart->play(IconButton::Fx::Pop);
        dirty = true;
    }
    bool const muted = c.muted();
    if (muted != m_lastMuted) {
        m_lastMuted = muted;
        m_mute->a11y.name = muted ? L"Unmute" : L"Mute";
        m_mute->tooltip = m_mute->a11y.name;
        dirty = true;
    }
    float const vol = muted ? 0.0f : c.audio.volume();
    if (vol != m_lastVol || (!m_volume->dragging() && m_volume->value() != vol)) {
        m_lastVol = vol;
        m_volume->setValue(vol);
        m_mute->setLevel(vol);
        dirty = true;
    }
    float const sp = c.audio.speed();
    if (sp != m_lastSpeed) {
        m_lastSpeed = sp;
        const bool slow = std::abs(sp - 0.85f) < 0.01f, fast = std::abs(sp - 1.25f) < 0.01f;
        m_slow->setActive(slow);
        m_fast->setActive(fast);
        if (m_ready) {
            if (slow) m_slow->play(IconButton::Fx::Bump);
            if (fast) m_fast->play(IconButton::Fx::Bump);
        }
        dirty = true;
    }
    bool const lyr = c.hasCur && c.lyrics.has;
    if (lyr != m_lastLyrics) {
        m_lastLyrics = lyr;
        m_lyricsSlot.animateTo(lyr ? 1.0f : 0.0f, 260);
        dirty = true;
    }
    m_ready = true;
    const double pos = c.hasCur ? c.audio.position() : 0.0, dur = c.hasCur ? c.audio.duration() : 0.0;
    if (!m_seek->dragging()) {
        float const v = dur > 0 ? static_cast<float>(pos / dur) : 0.0f;
        if (std::fabs(v - m_seek->value()) > 0.0004f) {
            m_seek->setValue(v);
            dirty = true;
        }
        int const sec = static_cast<int>(pos);
        if (sec != m_lastSec) {
            m_lastSec = sec;
            m_pos->setTextNoLayout(Wide(vw::FormatDuration(pos)));
            dirty = true;
        }
    }
    int const d = static_cast<int>(dur);
    if (d != m_lastDur) {
        m_lastDur = d;
        m_dur->setTextNoLayout(Wide(vw::FormatDuration(dur)));
        dirty = true;
    }
    if (dirty) invalidate();
}

}  // namespace cr
