#include "ui/Controls.h"
#include "ui/TextInput.h"

#include <algorithm>
#include <cwchar>

namespace cr {

namespace {

class DialogWidget : public Widget {
public:
    DialogWidget(std::wstring title, std::wstring message, const std::vector<DialogButton>& buttons)
        : m_title(std::move(title)), m_msg(std::move(message)) {
        a11y.role = Role::Pane;
        a11y.name = m_title;
        auto const row = std::make_shared<Stack>(false);
        row->spacing = 8;
        for (auto const& b : buttons) {
            auto const cb = b.onClick;
            row->add(std::make_shared<Button>(
                b.label,
                [cb] {
                    H()->closePopups();
                    if (cb) cb();
                },
                b.primary));
        }
        m_row = row;
        add(row);
    }
    Size measure(Size) override {
        auto const m = H()->text().measure(m_msg, bodyStyle(), 372);
        return Size{.w = 420, .h = 24 + 28 + 12 + std::ceil(m.height) + 24 + 40 + 20};
    }
    void arrange(Rect r) override {
        m_bounds = r;
        Size const d = m_row->desired(Size{.w = r.w, .h = 40});
        m_row->arrange(Rect{.x = r.w - 24 - d.w, .y = r.h - 20 - 40, .w = d.w, .h = 40});
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect const r = localBounds();
        p.fillRound(r, 22, pal.container);
        p.strokeRound(r, 22, 1, WithAlpha(pal.outlineVar, 0.8f));
        TextStyle t;
        t.size = 20;
        t.weight = 700;
        t.trim = false;
        auto const l = p.text().layout(m_title, t, r.w - 48);
        p.drawText(l.Get(), Point{.x = 24, .y = 22}, pal.text);
        auto const b = p.text().layout(m_msg, bodyStyle(), 372);
        p.drawText(b.Get(), Point{.x = 24, .y = 62}, pal.textDim);
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }

private:
    static TextStyle bodyStyle() {
        TextStyle s;
        s.size = 14;
        s.trim = false;
        return s;
    }
    std::wstring m_title, m_msg;
    std::shared_ptr<Stack> m_row;
};

}  // namespace

namespace {
class TextDialogWidget : public Widget {
public:
    TextDialogWidget(std::wstring title, const std::wstring& placeholder, const std::wstring& initial,
                     const std::wstring& okLabel, std::function<void(const std::wstring&)> onOk)
        : m_title(std::move(title)), m_onOk(std::move(onOk)) {
        a11y.role = Role::Pane;
        a11y.name = m_title;
        m_input = std::make_shared<TextInput>(placeholder);
        m_input->width = 372;
        m_input->searchIcon = false;
        m_input->a11y.name = m_title;
        m_input->setText(initial);
        auto const submit = [this] {
            std::wstring t = m_input->text();
            auto const cb = m_onOk;
            while (!t.empty() && t.back() == L' ')
                t.pop_back();
            if (t.empty()) return;
            H()->closePopups();
            if (cb) cb(t);
        };
        m_input->onSubmit = [submit](const std::wstring&) { submit(); };
        m_input->onEscape = [] { H()->closePopups(); };
        m_row = std::make_shared<Stack>(false);
        m_row->spacing = 8;
        m_row->add(std::make_shared<Button>(L"Cancel", [] { H()->closePopups(); }, false));
        m_row->add(std::make_shared<Button>(okLabel, submit, true));
        add(m_input);
        add(m_row);
    }
    std::shared_ptr<TextInput> input() const { return m_input; }
    Size measure(Size) override { return Size{.w = 420, .h = 24 + 28 + 18 + 40 + 24 + 40 + 20}; }
    void arrange(Rect r) override {
        m_bounds = r;
        m_input->arrange(Rect{.x = 24, .y = 66, .w = r.w - 48, .h = 40});
        Size const d = m_row->desired(Size{.w = r.w, .h = 40});
        m_row->arrange(Rect{.x = r.w - 24 - d.w, .y = r.h - 20 - 40, .w = d.w, .h = 40});
    }
    void paint(Painter& p) override {
        const Palette& pal = Pal();
        Rect const r = localBounds();
        p.fillRound(r, 22, pal.container);
        p.strokeRound(r, 22, 1, WithAlpha(pal.outlineVar, 0.8f));
        TextStyle t;
        t.size = 20;
        t.weight = 700;
        t.trim = false;
        auto const l = p.text().layout(m_title, t, r.w - 48);
        p.drawText(l.Get(), Point{.x = 24, .y = 22}, pal.text);
        paintChildren(p);
    }
    bool pointer(const PointerEvent& e) override { return e.type == PointerEvent::Down || e.type == PointerEvent::Up; }

private:
    std::wstring m_title;
    std::function<void(const std::wstring&)> m_onOk;
    std::shared_ptr<TextInput> m_input;
    std::shared_ptr<Stack> m_row;
};
}  // namespace

void ShowTextDialog(const std::wstring& title, const std::wstring& placeholder, const std::wstring& initial,
                    const std::wstring& okLabel, std::function<void(const std::wstring&)> onOk) {
    auto const d = std::make_shared<TextDialogWidget>(title, placeholder, initial, okLabel, std::move(onOk));
    H()->showPopup(d, Point{.x = -1, .y = -1}, true);
    d->input()->focusField();
}

void ShowDialog(const std::wstring& title, const std::wstring& message, const std::vector<DialogButton>& buttons) {
    auto const d = std::make_shared<DialogWidget>(title, message, buttons);
    H()->showPopup(d, Point{.x = -1, .y = -1}, true);  // negative: centred
}

}  // namespace cr
