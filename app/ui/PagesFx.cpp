// FX Studio: the live spectrum, tempo and pitch (with presets and a link), and the 10-band equaliser.
#include "core/App.h"
#include "ui/Panels.h"

#include <cmath>

namespace cr {

namespace {

struct EqPreset {
    const wchar_t* name;
    float g[10];
};
const EqPreset kEq[] = {
    {L"Flat", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},          {L"Bass boost", {6, 5, 4, 2, 1, 0, 0, 0, 0, 0}},
    {L"Treble boost", {0, 0, 0, 0, 0, 1, 2, 4, 5, 6}},  {L"Vocal", {-2, -2, -1, 1, 3, 4, 3, 1, 0, -1}},
    {L"Rock", {5, 4, 2, -1, -2, -1, 2, 3, 4, 5}},       {L"Pop", {-1, 1, 3, 4, 3, 0, -1, -1, 1, 2}},
    {L"Electronic", {5, 4, 1, 0, -2, 2, 1, 1, 4, 5}},   {L"Classical", {0, 0, 0, 0, 0, 0, -3, -3, -3, -5}},
    {L"Late night", {3, 2, 0, -2, -3, -2, 0, 1, 2, 2}},
};

std::shared_ptr<Panel> MakeCard(float spacing = 14) {
    auto c = std::make_shared<Panel>(true);
    c->padding = Insets(22, 18, 22, 20);
    c->spacing = spacing;
    c->cross = Align::Stretch;
    return c;
}

class FxPage : public ColumnPage {
public:
    FxPage() : ColumnPage(L"FX Studio", L"Shape the sound: tempo, pitch and the equaliser", 1020) {
        auto vis = MakeCard();
        vis->padding = Insets(22, 18, 22, 14);
        vis->add(std::make_shared<Spectrum>());
        fold->addSection(vis, true);
        buildTempoPitch();
        buildEq();
        syncFromEngine();
    }

    void shown() override { syncFromEngine(); }
    void tick() override {
        // the Now Playing quick buttons can change tempo / pitch behind our back
        if (Ctl().audio.speed() != m_lastSpeed || Ctl().audio.pitch() != m_lastPitch) syncTempo();
    }

private:
    void buildTempoPitch() {
        auto card = MakeCard(18);
        card->add(SectionHead(L"\xE945", L"Tempo and pitch"));
        auto presets = std::make_shared<WrapRow>();
        presets->hGap = presets->vGap = 8;
        auto add = [&](const wchar_t* name, float speed, float pitch) {
            presets->add(
                std::make_shared<Button>(name, [this, speed, pitch] { applySpeedPitch(speed, pitch); }, false));
        };
        add(L"Slower", 0.70f, 0.70f);
        add(L"Slowed", 0.85f, 0.85f);
        add(L"Normal", 1.0f, 1.0f);
        add(L"Nightcore", 1.25f, 1.25f);
        add(L"Faster", 1.50f, 1.50f);
        card->add(presets);
        auto fmt = [](double v) {
            wchar_t b[32];
            swprintf_s(b, L"%.2fx", v);
            return std::wstring(b);
        };
        m_tempo = std::make_shared<SliderRow>(L"\xE945", L"Tempo / speed", 0.5, 2.0, 0.05, 1.0, fmt, [this](double v) {
            applySpeedPitch((float)v, m_link->isOn() ? (float)v : Ctl().audio.pitch());
        });
        m_pitch = std::make_shared<SliderRow>(L"\xE8D6", L"Pitch", 0.5, 1.5, 0.05, 1.0, fmt, [this](double v) {
            applySpeedPitch(m_link->isOn() ? (float)v : Ctl().audio.speed(), (float)v);
        });
        card->add(m_tempo);
        card->add(m_pitch);
        std::shared_ptr<Switch> sw;
        card->add(SwitchRow(
            L"Link tempo and pitch",
            L"Moving one slider moves the other, like the classic vaporwave slow-down. Turn off to change them "
            L"separately.",
            Ctl().user.settings.linkSpeedPitch,
            [](bool on) {
                Ctl().user.settings.linkSpeedPitch = on;
                Ctl().user.markDirty();
            },
            &sw));
        m_link = sw;
        fold->addSection(card);
    }

    void applySpeedPitch(float speed, float pitch) {
        speed = std::clamp(speed, 0.5f, 2.0f);
        pitch = std::clamp(pitch, 0.5f, 1.5f);
        Ctl().audio.setSpeed(speed);
        Ctl().audio.setPitch(pitch);
        Ctl().user.settings.speed = speed;
        Ctl().user.settings.pitch = pitch;
        Ctl().user.markDirty();
        syncTempo();
    }
    void syncTempo() {
        m_lastSpeed = Ctl().audio.speed();
        m_lastPitch = Ctl().audio.pitch();
        m_tempo->set(m_lastSpeed);
        m_pitch->set(m_lastPitch);
    }

    void buildEq() {
        auto card = MakeCard(16);
        m_eqSwitch = std::make_shared<Switch>(Ctl().audio.eqEnabled());
        m_eqSwitch->a11y.name = L"Equaliser on";
        m_eqSwitch->onChange = [this](bool on) { setEqEnabled(on); };
        card->add(SectionHead(L"\xE9E9", L"Equaliser", m_eqSwitch));
        auto presets = std::make_shared<WrapRow>();
        for (const EqPreset& p : kEq) {
            const EqPreset* pp = &p;
            auto b = std::make_shared<Button>(
                p.name,
                [this, pp] {
                    for (int i = 0; i < 10; ++i)
                        setBand(i, pp->g[i]);
                    setEqEnabled(true);
                },
                false);
            presets->add(b);
        }
        card->add(presets);

        auto bands = std::make_shared<Stack>(false);
        bands->cross = Align::Stretch;
        for (int i = 0; i < vw::AudioEngine::kEqBands; ++i) {
            auto one = std::make_shared<Stack>(true);
            one->flex = 1;
            one->spacing = 6;
            one->cross = Align::Center;
            TextStyle vs;
            vs.size = 12;
            vs.weight = 650;
            vs.align = DWRITE_TEXT_ALIGNMENT_CENTER;
            auto val = std::make_shared<Label>(L"0", vs);
            val->accent = true;
            val->width = 48;
            one->add(val);
            auto bar = std::make_shared<Slider>();
            bar->vertical = true;
            bar->alwaysShowThumb = true;
            bar->width = 28;
            bar->height = 150;
            bar->step = 0.5f / 24.0f;
            float f = vw::AudioEngine::eqFrequency(i);
            wchar_t lbl[24];
            if (f >= 1000)
                swprintf_s(lbl, f >= 10000 ? L"%.0fk" : L"%.1fk", f / 1000.0f);
            else
                swprintf_s(lbl, L"%.0f", f);
            bar->a11y.name = std::wstring(L"Equaliser band ") + lbl + L" Hz";
            int band = i;
            bar->onChange = [this, band](float v, bool) {
                float db = std::round((v * 24.0f - 12.0f) * 2.0f) / 2.0f;
                setBand(band, db);
                if (!Ctl().audio.eqEnabled()) setEqEnabled(true);
            };
            one->add(bar);
            TextStyle fs;
            fs.size = 11.5f;
            fs.align = DWRITE_TEXT_ALIGNMENT_CENTER;
            auto fl = std::make_shared<Label>(lbl, fs, true);
            fl->width = 48;
            one->add(fl);
            bands->add(one);
            m_bars.push_back(bar);
            m_vals.push_back(val);
        }
        card->add(bands);
        fold->addSection(card);
    }

    void setBand(int i, float db) {
        db = std::clamp(db, -12.0f, 12.0f);
        Ctl().audio.setEqGain(i, db);
        Ctl().user.settings.eqGains[(size_t)i] = db;
        Ctl().user.markDirty();
        showBand(i, db);
    }
    void showBand(int i, float db) {
        m_bars[(size_t)i]->setValue((db + 12.0f) / 24.0f);
        wchar_t b[16];
        swprintf_s(b, db > 0 ? L"+%.1f" : L"%.1f", db);
        m_vals[(size_t)i]->setTextNoLayout(b);
    }
    void setEqEnabled(bool on) {
        Ctl().audio.setEqEnabled(on);
        Ctl().user.settings.eqEnabled = on;
        Ctl().user.markDirty();
        m_eqSwitch->set(on);
    }

    void syncFromEngine() {
        syncTempo();
        for (int i = 0; i < 10; ++i)
            showBand(i, Ctl().audio.eqGain(i));
        m_eqSwitch->set(Ctl().audio.eqEnabled(), false);
        m_link->set(Ctl().user.settings.linkSpeedPitch, false);
    }

    std::shared_ptr<SliderRow> m_tempo, m_pitch;
    std::shared_ptr<Switch> m_link, m_eqSwitch;
    std::vector<std::shared_ptr<Slider>> m_bars;
    std::vector<std::shared_ptr<Label>> m_vals;
    float m_lastSpeed = -1, m_lastPitch = -1;
};

}  // namespace

std::shared_ptr<Page> MakeFxPage() {
    return std::make_shared<FxPage>();
}

}  // namespace cr
