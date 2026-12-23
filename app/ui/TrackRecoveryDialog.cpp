// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "core/TrackRecovery.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/Scroll.h"
#include "ui/TrackActions.h"
#include "util/I18n.h"

#include <chrono>
#include <future>

namespace cr {
namespace {
class RecoveryCard : public art_detail::ModalCard {
 public:
  RecoveryCard() : ModalCard(Tr(L"Track Recovery"), 620) {
    auto const explanation = DimLabel(
        Tr(L"Restore recovery copies saved by earlier versions to their original location. New "
           L"network deletions are permanent. Existing files are never overwritten."),
        13, 400);
    explanation->style.trim = false;
    add(explanation);
    m_list = std::make_shared<Stack>(true);
    m_list->spacing = 12;
    m_list->cross = Align::Stretch;
    auto const scroll = std::make_shared<ScrollView>();
    scroll->height = 270;
    scroll->setContent(m_list);
    add(scroll);
    m_status = DimLabel(L"", 13, 400);
    m_status->style.trim = false;
    add(m_status);
    m_close = std::make_shared<Button>(Tr(L"Close"), [] { H()->closePopups(); });
    add(art_detail::ButtonRow({m_close}));
    refresh();
  }
  bool captureKey(const KeyEvent& e) override {
    if (e.vk == VK_ESCAPE) {
      if (!m_job.valid()) H()->closePopups();
      return true;
    }
    return false;
  }
  void paint(Painter& painter) override {
    ModalCard::paint(painter);
    if (!m_job.valid()) return;
    if (m_job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      H()->requestFrameAfter(30);
      return;
    }
    if (m_queued) return;
    m_queued = true;
    auto const weak =
        std::weak_ptr<RecoveryCard>(std::static_pointer_cast<RecoveryCard>(shared_from_this()));
    H()->defer([weak] {
      if (auto const self = weak.lock()) {
        TrackFileResult result;
        try {
          result = self->m_job.get();
        } catch (...) {
          result.error = Tr(L"Restore could not finish. The recovery copy was kept.");
        }
        self->m_queued = false;
        self->m_close->setEnabled(true);
        if (result.ok) Ctl().lib.rescan(false);
        self->refresh();
        bool const restored = result.ok && result.error.empty();
        self->m_status->setText(restored ? Tr(L"Track restored to its original location.")
                                         : result.error);
      }
    });
  }

 private:
  void refresh() {
    m_list->clearChildren();
    m_restoreButtons.clear();
    auto const entries = ListTrackRecovery();
    if (entries.empty()) {
      auto const empty = DimLabel(Tr(L"No network tracks are waiting to be restored."), 14, 400);
      empty->style.trim = false;
      m_list->add(empty);
    }
    for (auto const& entry : entries) {
      auto const block = std::make_shared<Stack>(true);
      block->spacing = 5;
      block->cross = Align::Stretch;
      auto const row = std::make_shared<Stack>(false);
      row->spacing = 12;
      row->cross = Align::Center;
      auto const title =
          DimLabel(std::filesystem::path(entry.original).filename().wstring(), 14, 600);
      title->flex = 1;
      row->add(title);
      auto const restore =
          std::make_shared<Button>(Tr(L"Restore"), [this, id = entry.id] { start(id); });
      restore->tooltip = Tr(L"Restore to the original network location");
      row->add(restore);
      m_restoreButtons.push_back(restore);
      block->add(row);
      auto const path = DimLabel(entry.original, 12, 400);
      path->style.trim = false;
      block->add(path);
      auto const location = DimLabel(entry.recycled ? Tr(L"Recovery copy: Windows Recycle Bin")
                                                    : Tr(L"Recovery copy: local recovery folder"),
                                     12, 400);
      block->add(location);
      m_list->add(block);
    }
    invalidateLayout();
  }
  void start(const std::string& id) {
    if (m_job.valid()) return;
    try {
      m_job = std::async(std::launch::async, [id = id] { return RestoreDeletedTrack(id); });
    } catch (...) {
      m_status->setText(Tr(L"Could not start restoring this track."));
      return;
    }
    for (auto const& button : m_restoreButtons)
      button->setEnabled(false);
    m_close->setEnabled(false);
    m_status->setText(Tr(L"Restoring and verifying the track..."));
    invalidate();
  }
  std::shared_ptr<Stack> m_list;
  std::shared_ptr<Label> m_status;
  std::shared_ptr<Button> m_close;
  std::vector<std::shared_ptr<Button>> m_restoreButtons;
  std::future<TrackFileResult> m_job;
  bool m_queued = false;
};
}  // namespace
void ShowTrackRecovery() {
  H()->closePopups();
  H()->showPopup(std::make_shared<RecoveryCard>(), {.x = -1, .y = -1}, true);
}
}  // namespace cr
