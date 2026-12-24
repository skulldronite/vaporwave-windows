// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/PadEditor.h"

#include "core/App.h"
#include "ui/Panels.h"
#include "util/I18n.h"

#include <algorithm>
#include <chrono>
#include <vector>

namespace cr {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto kCaptureTime = std::chrono::seconds(8);

class PadEditor : public Panel {
 public:
  PadEditor() : Panel(true), m_draft(Ctl().user.settings.padBindings) {
    padding = Insets(20);
    spacing = 12;
    cross = Align::Stretch;
    focusable = true;
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Customize Controller");
    add(SectionHead(L"\xE7FC", a11y.name));
    m_message = DimLabel(Tr(kIdle), 12.5f, 400);
    add(m_message);
    auto const scroll = std::make_shared<ScrollView>();
    scroll->flex = 1;
    auto const rows = std::make_shared<Stack>(true);
    rows->spacing = 6;
    rows->padding = Insets(0, 0, 12, 0);  // keeps the buttons clear of the scroll bar
    rows->cross = Align::Stretch;
    for (size_t command = 0; command < vw::kPadCommands; ++command)
      rows->add(row(command));
    scroll->setContent(rows);
    add(scroll);
    auto const actions = std::make_shared<WrapRow>();
    actions->hGap = 8;
    actions->add(std::make_shared<Button>(Tr(L"Restore Defaults"), [this] {
      stopCapture();
      m_draft = vw::DefaultPadBindings();
      refresh();
    }));
    actions->add(std::make_shared<Button>(Tr(L"Cancel"), [this] { close(false); }));
    m_save = std::make_shared<Button>(Tr(L"Save"), [this] { close(true); }, true);
    actions->add(m_save);
    add(actions);
  }
  Size measure(Size avail) override {
    return {.w = std::min(640.0f, avail.w - 32), .h = std::min(620.0f, avail.h - 80)};
  }
  bool captureKey(const KeyEvent& e) override {
    if (!m_waiting || e.vk != VK_ESCAPE) return false;
    stopCapture();
    return true;
  }

 private:
  static constexpr const wchar_t* kIdle = TrNoop(
      L"Choose a command, then press the button you want for it. If that button already has a "
      L"job, the two commands trade places. The D-pad and left stick always move around.");

  std::shared_ptr<Widget> row(size_t command) {
    auto const line = std::make_shared<Stack>(false);
    line->spacing = 12;
    line->cross = Align::Center;
    auto const name =
        std::make_shared<Label>(vw::PadCommandName(command), TextStyle{.weight = 600});
    name->flex = 1;
    line->add(name);
    auto const button = std::make_shared<Button>(L"", [this, command] { begin(command); });
    button->width = 130;
    button->a11y.name = Fmt(L"Change button for {}", vw::PadCommandName(command));
    m_buttons.push_back(button);
    line->add(button);
    refresh();
    return line;
  }
  void refresh() {
    for (size_t command = 0; command < m_buttons.size(); ++command)
      m_buttons[command]->setLabel(vw::PadButtonName(m_draft[command]));
  }
  void highlight(size_t command) {  // the button about to be changed; none when out of range
    for (size_t i = 0; i < m_buttons.size(); ++i)
      m_buttons[i]->setFilled(i == command);
  }
  void begin(size_t command) {
    stopCapture();
    m_waiting = true;
    highlight(command);
    m_until = Clock::now() + kCaptureTime;
    watch(++m_session);
    m_message->setText(
        Fmt(L"Press a controller button for {}. Escape cancels.", vw::PadCommandName(command)));
    H()->capturePadButton([this, command](vw::PadButton button) {
      m_waiting = false;
      highlight(vw::kPadCommands);
      vw::RebindPad(m_draft, static_cast<vw::PadCommand>(command), button);
      m_message->setText(Fmt(L"{} is now on {}.", vw::PadCommandName(command),
                             vw::PadButtonName(static_cast<size_t>(button))));
      refresh();
      if (command < m_buttons.size()) H()->setFocus(m_buttons[command].get());
    });
  }
  // checks on the 30 Hz tick whether the wait for a button ran out (B may itself be rebound, so
  // the pad alone cannot be trusted to cancel)
  void watch(int session) {
    auto const self = std::weak_ptr<Widget>(shared_from_this());
    H()->defer([self, session, this] {
      if (self.expired() || !m_waiting || session != m_session) return;
      if (Clock::now() > m_until) {
        stopCapture();
        m_message->setText(Tr(L"No button was pressed. Choose a command to try again."));
      } else {
        watch(session);
      }
    });
  }
  void stopCapture() {
    if (!m_waiting) return;
    m_waiting = false;
    highlight(vw::kPadCommands);
    H()->capturePadButton(nullptr);
    m_message->setText(Tr(kIdle));
  }
  void close(bool save) {
    stopCapture();
    if (save && vw::PadBindingsValid(m_draft)) {
      Ctl().user.settings.padBindings = m_draft;
      Ctl().user.markDirty();
      H()->setPadBindings(m_draft);
      H()->showToast(Tr(L"Controller buttons saved"));
    }
    H()->closePopups();
  }

  vw::PadBindings m_draft;
  std::vector<std::shared_ptr<Button>> m_buttons;
  std::shared_ptr<Label> m_message;
  std::shared_ptr<Button> m_save;
  Clock::time_point m_until;
  bool m_waiting = false;
  int m_session = 0;
};
}  // namespace

void ShowPadEditor() {
  H()->showPopup(std::make_shared<PadEditor>(), Point{.x = -1, .y = -1}, true);
}
}  // namespace cr
