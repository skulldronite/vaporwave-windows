// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "core/TrackRecovery.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/TrackActions.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <chrono>
#include <future>

namespace cr {
namespace {
class DeleteTrackCard : public art_detail::ModalCard {
 public:
  explicit DeleteTrackCard(vw::Track track)
      : ModalCard(IsNetworkTrack(Wide(track.path)) ? Tr(L"Permanently delete track?")
                                                   : Tr(L"Delete Track?"),
                  460),
        m_track(std::move(track)) {
    m_network = IsNetworkTrack(Wide(m_track.path));
    auto const text =
        DimLabel(m_network ? Tr(L"Permanently delete this audio file from the network drive and "
                                L"remove it from your library, queue and playlists?")
                           : Tr(L"Move this audio file to the Recycle Bin and remove it from your "
                                L"library, queue and playlists?"),
                 14, 400);
    text->style.trim = false;
    add(text);
    auto const title = DimLabel(Wide(m_track.title), 14, 650);
    title->style.trim = false;
    add(title);
    auto const path = DimLabel(Wide(m_track.path), 12, 400);
    path->style.trim = false;
    add(path);
    m_status = DimLabel(m_network ? Tr(L"This file will not go to the Recycle Bin. It cannot be "
                                       L"restored through Vaporwave or the Windows Recycle Bin.")
                                  : Tr(L"The file can be restored from the Windows Recycle Bin."),
                        12, 400);
    m_status->style.trim = false;
    add(m_status);
    m_cancel = std::make_shared<Button>(Tr(L"Cancel"), [] { H()->closePopups(); }, false);
    m_delete = std::make_shared<Button>(
        m_network ? Tr(L"Delete Permanently") : Tr(L"Move to Recycle Bin"), [this] { begin(); },
        true);
    add(art_detail::ButtonRow({m_cancel, m_delete}));
  }
  bool captureKey(const KeyEvent& event) override {
    if (event.vk == VK_ESCAPE) {
      if (!m_busy) H()->closePopups();
      return true;
    }
    return false;
  }
  void focusCancel() { H()->setFocus(m_cancel.get()); }
  void paint(Painter& painter) override {
    ModalCard::paint(painter);
    if (!m_busy || m_queued) return;
    m_queued = true;
    auto const weak = std::weak_ptr<DeleteTrackCard>(
        std::static_pointer_cast<DeleteTrackCard>(shared_from_this()));
    H()->defer([weak] {
      if (auto const card = weak.lock()) {
        card->m_queued = false;
        card->poll();
      }
    });
  }

 private:
  void begin() {
    if (m_busy) return;
    m_busy = true;
    m_delete->setEnabled(false);
    m_cancel->setEnabled(false);
    m_current = Ctl().hasCur && Ctl().cur.id == m_track.id;
    if (m_current) {
      m_resume = Ctl().audio.playing();
      m_position = Ctl().audio.position();
      Ctl().audio.clear();
    }
    m_started = NowMs();
    m_status->setText(m_network ? Tr(L"Permanently deleting the network file...")
                                : Tr(L"Moving file to the Recycle Bin..."));
    invalidate();
  }
  void fail(std::wstring message =
                Tr(L"Could not delete this file. Nothing was removed from your library.")) {
    if (m_current && Ctl().hasCur && Ctl().cur.id == m_track.id)
      Ctl().audio.load(m_track.path, m_track.durationSec, m_position, m_resume);
    m_busy = false;
    m_delete->setEnabled(true);
    m_cancel->setEnabled(true);
    m_status->setText(std::move(message));
  }
  void poll() {
    if (!m_job.valid()) {
      if (m_current && !Ctl().audio.decoderReleased()) {
        if (NowMs() - m_started > 3000) {
          fail();
          return;
        }
        H()->requestFrameAfter(30);
        return;
      }
      auto const path = Wide(m_track.path);
      bool const network = m_network;
      try {
        m_job = std::async(std::launch::async, [path = path, network = network] {
          if (network) return PermanentlyDeleteNetworkTrack(path);
          return TrackFileResult{
              .ok = RecycleLocalTrack(path),
              .error = Tr(L"Could not move this file to the Recycle Bin. The original was kept.")};
        });
      } catch (...) {
        fail();
        return;
      }
    }
    if (m_job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      H()->requestFrameAfter(30);
      return;
    }
    TrackFileResult result;
    try {
      result = m_job.get();
    } catch (...) {
      result = {};  // counts as not deleted
    }
    if (!result.ok) {
      fail(result.error.empty()
               ? Tr(L"Could not delete this track. Nothing was removed from your library.")
               : result.error);
      return;
    }
    Ctl().trackDeleted(m_track, m_resume);
    H()->images().clear();
    H()->closePopups();
    H()->showToast(m_network ? Tr(L"Track permanently deleted")
                             : Tr(L"Track moved to the Recycle Bin"));
  }
  vw::Track m_track;
  std::shared_ptr<Button> m_cancel, m_delete;
  std::shared_ptr<Label> m_status;
  std::future<TrackFileResult> m_job;
  bool m_busy = false, m_queued = false, m_current = false, m_resume = false, m_network = false;
  double m_position = 0, m_started = 0;
};
}  // namespace
bool MoveTrackFileToRecycleBin(const std::wstring& path) {
  return RecycleLocalTrack(path);
}
void ConfirmDeleteTrack(const vw::Track& track) {
  H()->closePopups();
  auto const card = std::make_shared<DeleteTrackCard>(track);
  H()->showPopup(card, {.x = -1, .y = -1}, true);
  card->focusCancel();
}
}  // namespace cr
