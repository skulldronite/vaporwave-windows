#include "core/App.h"
#include "ui/DefaultArt.h"
#include "ui/MatIcons.h"
#include "ui/NowPlayingInternal.h"
#include "ui/TrackList.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>

namespace cr {

using namespace now_playing_detail;

// -------------------------------------------------------------------------------------------- following the controller
void NowPlayingView::Impl::sideCover(bool prevSide) {
    auto const& c = Ctl();
    const auto& items = c.queue.items();
    const int cur = c.queue.current(), n = static_cast<int>(items.size());
    int side = cur + (prevSide ? -1 : 1);  // queue index of the neighbouring song
    if ((side < 0 || side >= n) && n > 1 && c.queue.repeat() == vw::RepeatMode::All) side = prevSide ? n - 1 : 0;
    auto const img = prevSide ? prevCover : nextCover;
    bool const ok = c.hasCur && cur >= 0 && side >= 0 && side < n && side != cur && c.snap;
    const vw::Track* t = ok ? c.snap->find(items[static_cast<size_t>(side)].id) : nullptr;
    (prevSide ? hasPrev : hasNext) = t != nullptr;
    img->setBitmap(nullptr);
    img->noArt = false;
    if (t == nullptr) return;
    ItemData d;
    FillCover(d, *t, 300);
    img->noArt = d.imageKey.empty();
    if (d.imageKey.empty()) return;
    std::weak_ptr<ImageView> const wk = img;
    std::string const key = d.imageKey;
    if (auto const b = H()->images().peek(key))
        img->setBitmap(b);
    else
        H()->images().request(key, d.imageLoader, [wk, key = key]() {
            if (auto const v = wk.lock()) v->setBitmap(H()->images().peek(key));
        });
}

void NowPlayingView::Impl::updateTrack() {
    auto const& c = Ctl();
    for (auto* button : {prev.get(), next.get(), back5.get(), fwd5.get(), heart.get(), addPl.get()})
        button->setEnabled(c.hasCur);
    seek->setEnabled(c.hasCur);
    if (!c.hasCur) {
        title->setTextNoLayout(L"Nothing playing");
        sub->setTextNoLayout(L"Pick a song to start");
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
            int const position = c.queue.current();
            slideDir = lastQueuePos >= 0 && position >= 0 && position < lastQueuePos ? -1.0f : 1.0f;
            slide.set(0);
            slide.animateTo(1, 320);
        }
    }
    lastQueuePos = c.hasCur ? c.queue.current() : -1;
    sideCover(true);
    sideCover(false);
    geomDirty = true;
    cr::NowPlayingView::invalidateLayout();
}

void NowPlayingView::Impl::loadCover() {
    auto const& c = Ctl();
    if (!c.hasCur) return;
    int const px = wantPx();
    if (px == coverPx) return;
    coverPx = px;
    ItemData d;
    FillCover(d, c.cur, px);
    coverKey = d.imageKey;
    uint64_t const tk = ++token;
    if (d.imageKey.empty()) {
        setAccent(Pal().primary);
        return;
    }
    auto const apply = [this, tk, key = d.imageKey]() {
        if (tk != token) return;
        cover->setBitmap(H()->images().peek(key));
        float rgb[3];
        if (!accentSet && H()->images().accent(key, rgb)) {
            accentSet = true;
            setAccent(Color{.r = std::clamp(rgb[0] * 1.15f, 0.0f, 1.0f),
                            .g = std::clamp(rgb[1] * 1.15f, 0.0f, 1.0f),
                            .b = std::clamp(rgb[2] * 1.15f, 0.0f, 1.0f),
                            .a = 1});
        }
        cr::NowPlayingView::invalidate();
    };
    if (H()->images().peek(d.imageKey) != nullptr)
        apply();
    else
        H()->images().request(d.imageKey, d.imageLoader, apply);
}

void NowPlayingView::Impl::updateQueue() const {
    qItems->setCount(queueCount());
    qItems->rebind();
    qScroll->scrollTo(qScroll->offset(), false);
    if (tab == 0) panelTitle->setText(Wide("Queue  -  " + std::to_string(queueCount()) + " songs"));
}

void NowPlayingView::Impl::updateLyrics(double posSec) {
    auto const& L = Ctl().lyrics;
    bool const has = L.has;
    if (has != lastLyrics) {
        lastLyrics = has;
        tabLyrics->visible = has;
        if (!has && tab == 1)
            setTab(0);
        else
            setTab(tab);
    }
    if (!panelOpen || tab != 1) return;
    if (L.synced) {
        int const active = L.activeIndex(posSec);
        if (active != lastLine) {
            lastLine = active;
            lyItems->setActive(active);
            if (active >= 0)
                lyScroll->scrollTo(std::max(0.0f, lyItems->centreFor(active) - lyScroll->bounds().h / 2), true);
        }
    }
}

void NowPlayingView::tick() {
    syncVisibility();
    auto const& c = Ctl();
    auto& im = *m;
    if (c.trackSerial != im.seenTrack || im.seek->a11y.enabled != c.hasCur) {
        im.seenTrack = c.trackSerial;
        im.updateTrack();
        im.plainLabel->setContent(Wide(c.lyrics.plain));
        std::vector<std::wstring> lines;
        lines.reserve(c.lyrics.lines.size());
        for (auto const& line : c.lyrics.lines)
            lines.push_back(Wide(line.text));
        im.lyItems->setLines(std::move(lines));
        im.lyScroll->scrollTo(0, false);
        im.plainScroll->scrollTo(0, false);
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
    bool const playing = c.audio.playing();
    if (playing != im.lastPlaying) {
        im.lastPlaying = playing;
        im.play->setPlaying(playing, im.ready);
        im.play->a11y.name = playing ? L"Pause" : L"Play";
        im.glowPlay.animateTo(playing ? 1.0f : 0.0f, 500);
    }
    bool const shuf = c.queue.shuffle();
    if (shuf != im.lastShuffle) {
        im.lastShuffle = shuf;
        im.shuffle->setActive(shuf);
        if (im.ready) im.shuffle->play(IconButton::Fx::Flip);
    }
    int const rep = static_cast<int>(c.queue.repeat());
    if (rep != im.lastRepeat) {
        im.lastRepeat = rep;
        im.repeat->setActive(rep != 0);
        im.repeat->setBadge(rep == 2 ? L"1" : L"");
        if (im.ready) im.repeat->play(IconButton::Fx::Bump);
    }
    bool const fav = c.hasCur && c.user.isFavourite(c.cur.id);
    if (fav != im.lastFav) {
        im.lastFav = fav;
        im.heart->setGlyph(fav ? mat::Favorite : mat::FavoriteBorder);
        im.heart->setActive(fav);
        if (im.ready && fav) im.heart->play(IconButton::Fx::Pop);
    }
    bool const muted = c.muted();
    if (muted != im.lastMuted) {
        im.lastMuted = muted;
        im.mute->a11y.name = muted ? L"Unmute" : L"Mute";
        im.mute->tooltip = im.mute->a11y.name;
    }
    float const vol = muted ? 0.0f : c.audio.volume();
    if (vol != im.lastVol || (!im.volume->dragging() && im.volume->value() != vol)) {
        im.lastVol = vol;
        im.volume->setValue(vol);
        im.mute->setLevel(vol);
    }
    float const sp = c.audio.speed();
    if (sp != im.lastSpeed) {
        im.lastSpeed = sp;
        im.slowed->setActive(std::abs(sp - 0.85f) < 0.01f);
        im.nightcore->setActive(std::abs(sp - 1.25f) < 0.01f);
        if (im.ready) {
            if (std::abs(sp - 0.85f) < 0.01f) im.slowed->play(IconButton::Fx::Bump);
            if (std::abs(sp - 1.25f) < 0.01f) im.nightcore->play(IconButton::Fx::Bump);
        }
    }
    const double posSec = c.hasCur ? c.audio.position() : 0.0, d = c.hasCur ? c.audio.duration() : 0.0;
    if (!im.seek->dragging()) {
        float const v = d > 0 ? static_cast<float>(posSec / d) : 0.0f;
        if (std::fabs(v - im.seek->value()) > 0.0004f) im.seek->setValue(v);
        int const sec = static_cast<int>(posSec);
        if (sec != im.lastSec) {
            im.lastSec = sec;
            im.pos->setTextNoLayout(Wide(vw::FormatDuration(posSec)));
        }
    }
    int const di = static_cast<int>(d);
    if (di != im.lastDur) {
        im.lastDur = di;
        im.dur->setTextNoLayout(Wide(vw::FormatDuration(d)));
    }
    im.updateLyrics(posSec);
    im.ready = true;
    im.ensureGlow();
    invalidate();
}

void NowPlayingView::Impl::queueDrag(int from, float dy, bool drop) const {
    int const count = queueCount();
    int const to = std::clamp(from + static_cast<int>(std::lround(dy / 58.0f)), 0, std::max(0, count - 1));
    for (int i = 0; i < count; ++i)
        if (auto* row = dynamic_cast<QueueRow*>(qItems->realized(i))) row->setMark(0);
    if (!drop) {
        if (to != from)
            if (auto* row = dynamic_cast<QueueRow*>(qItems->realized(to))) row->setMark(to > from ? 1 : -1);
        return;
    }
    if (to != from) {
        Ctl().queue.move(from, to);
        ++Ctl().queueSerial;
    } else
        qItems->rebind();
}

}  // namespace cr
