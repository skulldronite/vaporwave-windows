#pragma once

#include "ui/NowPlaying.h"
#include "ui/NowPlayingRows.h"
#include "ui/SelectableText.h"
#include "ui/SyncedLyrics.h"
#include "ui/VolumeButton.h"

namespace cr {

namespace now_playing_detail {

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

struct GlowMasks {
    uint32_t gen = 0;
    ComPtr<ID2D1Bitmap1> wide, tight;
    static constexpr float kCover = 400, kSize = 1000;
};

ComPtr<ID2D1Bitmap1> MakeMask(Gfx const& g, float blur);

}  // namespace now_playing_detail

struct NowPlayingView::Impl {
    NowPlayingView& np;
    explicit Impl(NowPlayingView& n) : np(n) {}

    std::shared_ptr<IconButton> closeBtn, panelBtn, shuffle, prev, back5, play, fwd5, next, repeat, addPl, slowed,
        heart, nightcore, fxBtn;
    std::shared_ptr<VolumeButton> mute;
    std::shared_ptr<Slider> seek, volume;
    std::shared_ptr<Label> title, sub, pos, dur, panelTitle;
    std::shared_ptr<SelectableText> plainLabel;
    std::shared_ptr<now_playing_detail::ClickImage> cover, prevCover, nextCover;
    std::shared_ptr<Widget> panel;
    std::shared_ptr<Button> tabQueue, tabLyrics, clear;
    std::shared_ptr<VirtualItems> qItems;
    std::shared_ptr<SyncedLyrics> lyItems;
    std::shared_ptr<ScrollView> qScroll, lyScroll, plainScroll, lyricsNone;

    bool panelOpen = false, geomDirty = true;
    int tab = 0;  // 0 queue, 1 lyrics
    AnimatedFloat split{0}, glowPlay{0}, slide{1}, accT{1};
    float slideDir = 1;
    Color accA, accB;
    uint64_t seenTrack = ~0ull, seenQueue = ~0ull, seenUser = ~0ull;
    int lastSec = -1, lastDur = -1, lastRepeat = -1, lastLine = -2, lastQueuePos = -1;
    bool ready = false;
    vw::TrackId shownId = 0;
    bool lastPlaying = false, lastShuffle = false, lastFav = false, lastMuted = false, hasPrev = false, hasNext = false,
         lastLyrics = false;
    float lastVol = -1, lastSpeed = -1;
    std::string coverKey;
    int coverPx =
        0;  // decode size of the big cover (about its on-screen size: the GPU shows minified pictures with sparkles)
    [[nodiscard]] int wantPx() const {
        return std::clamp(static_cast<int>(std::ceil(carS * H()->scale() / 16.0f)) * 16, 256, 1280);
    }
    void loadCover();
    uint64_t token = 0;
    bool accentSet = false;
    now_playing_detail::GlowMasks glow;
    Rect artSlot{}, panelRect{};
    float carS = 0, carDx = 0, carSide = 0;
    int dragFrom = -1;

    void build();
    void place();
    void updateTrack();
    void updateQueue() const;
    void updateLyrics(double posSec);
    void setPanel(bool on);
    void setTab(int t);
    void ensureGlow();
    [[nodiscard]] Color accent() const {
        return Ctl().user.settings.artColors && !Pal().highContrast ? Mix(accA, accB, accT.value()) : Pal().primary;
    }
    void setAccent(Color c) {
        accA = accent();
        accB = c;
        accT.set(0);
        accT.animateTo(1, 500);
    }
    void sideCover(bool prevSide);
    [[nodiscard]] static int queueCount() { return static_cast<int>(Ctl().queue.items().size()); }
    void queueDrag(int from, float dy, bool drop) const;
};

}  // namespace cr
