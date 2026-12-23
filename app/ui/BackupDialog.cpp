// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/BackupDialog.h"

#include "core/App.h"
#include "core/Language.h"
#include "core/Pickers.h"
#include "gfx/CoverDiskCache.h"
#include "ui/ArtDialogWidgets.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <chrono>
#include <future>
#include <memory>

namespace cr {
namespace {

using backup_detail::ChoiceCard;

std::filesystem::path ArtDir() {
  return vw::AppDataDir() / L"playlist-art";
}

// Shown while song files are read, so the window never freezes. `job` runs on another thread;
// `then` runs here once it is done.
class BusyCard : public art_detail::ModalCard {
 public:
  BusyCard(const std::wstring& title, std::function<void()> job, std::function<void()> then)
      : ModalCard(title, 420), m_then(std::move(then)) {
    auto const note = DimLabel(Tr(L"Reading your songs. This can take a moment."), 13, 400);
    note->style.trim = false;
    add(note);
    m_job = std::async(std::launch::async, std::move(job));
  }
  bool captureKey(const KeyEvent& e) override { return e.vk == VK_ESCAPE; }
  void paint(Painter& p) override {
    ModalCard::paint(p);
    if (m_queued) return;
    if (m_job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      H()->requestFrameAfter(30);
      return;
    }
    m_queued = true;
    H()->defer([then = m_then, job = &m_job, keep = shared_from_this()] {
      H()->closePopups();
      try {
        job->get();
      } catch (const std::exception&) {
        H()->showToast(Tr(L"That did not work. Nothing was changed."));
        return;
      }
      then();
    });
  }

 private:
  std::function<void()> m_then;
  std::future<void> m_job;
  bool m_queued = false;
};

void Busy(const std::wstring& title, std::function<void()> job, std::function<void()> then) {
  H()->showPopup(std::make_shared<BusyCard>(title, std::move(job), std::move(then)),
                 {.x = -1, .y = -1}, true);
}

struct Restore {
  vw::Backup mine, theirs;
  size_t missing = 0;
  std::string error;
};

void Apply(const Restore& restore, const vw::Backup& result) {
  std::string error;
  // what is here now is saved first, so a restore can always be undone
  if (!vw::WriteBackupFile(vw::AppDataDir() / L"before-restore.xml", restore.mine, error)) {
    H()->showToast(Tr(L"Could not save the current setup first. Nothing was changed."));
    return;
  }
  auto& c = Ctl();
  vw::ApplyBackup(c.user, result, ArtDir());
  c.applySettingsToEngine();
  c.lib.setFolders(c.user.settings.folders);
  c.lib.rescan(false);
  CoverDiskSetLimit(c.user.settings.artworkCacheMiB << 20U);
  c.user.save();
  H()->defer([missing = restore.missing] {
    RebuildInterface();
    H()->defer([missing] {
      H()->showToast(missing == 0
                         ? Tr(L"Backup restored.")
                         : Fmt(L"Backup restored. Songs not found on this PC: {}", missing));
    });
  });
}

class RestoreCard : public art_detail::ModalCard {
 public:
  explicit RestoreCard(std::shared_ptr<Restore> restore)
      : ModalCard(Tr(L"Restore Backup"), 520), m_restore(std::move(restore)) {
    auto const replace = std::make_shared<ChoiceCard>(
        Tr(L"Replace"), Tr(L"Use the backup's settings and lists instead of the ones here."));
    replace->onClick = [r = m_restore] {
      H()->closePopups();
      Apply(*r, r->theirs);
    };
    auto const merge = std::make_shared<ChoiceCard>(
        Tr(L"Merge"),
        Tr(L"Keep both. Changed settings win over defaults, and lists are combined."));
    merge->onClick = [r = m_restore] {
      H()->closePopups();
      auto conflicts = vw::FindConflicts(r->mine, r->theirs);
      if (conflicts.empty()) {
        vw::Backup merged;
        vw::MergeBackups(r->mine, r->theirs, {}, merged);
        Apply(*r, merged);
        return;
      }
      backup_detail::ShowConflicts(std::move(conflicts), [r](const auto& answers) {
        vw::Backup merged;
        vw::MergeBackups(r->mine, r->theirs, answers, merged);
        Apply(*r, merged);
      });
    };
    add(replace);
    add(merge);
    auto const note = DimLabel(Tr(L"Your current setup is saved first."), 12.5f, 400);
    note->style.trim = false;
    add(note);
    add(art_detail::ButtonRow(
        {std::make_shared<Button>(Tr(L"Cancel"), [] { H()->closePopups(); })}));
  }
  bool captureKey(const KeyEvent& e) override {
    if (e.vk != VK_ESCAPE) return false;
    H()->closePopups();
    return true;
  }

 private:
  std::shared_ptr<Restore> m_restore;
};

}  // namespace

void ShowBackUp() {
  std::wstring const file = PickBackupFile(H()->hwnd(), true);
  if (file.empty()) return;
  auto const saved = std::make_shared<bool>(false);
  // copies, so the other thread never reads what the app is changing
  auto const user = std::make_shared<vw::UserData>(Ctl().user);
  auto const library = Ctl().snap;
  Busy(
      Tr(L"Backing Up"),
      [file = file, saved = saved, user = user, library = library] {
        vw::Backup current;
        vw::CaptureBackup(*user, *library, current);
        std::string error;
        *saved = vw::WriteBackupFile(file, current, error);
      },
      [saved] {
        H()->showToast(*saved ? Tr(L"Backup saved.") : Tr(L"Could not save the backup there."));
      });
}

void ShowRestore() {
  std::wstring const file = PickBackupFile(H()->hwnd(), false);
  if (file.empty()) return;
  auto const restore = std::make_shared<Restore>();
  auto const user = std::make_shared<vw::UserData>(Ctl().user);
  auto const library = Ctl().snap;
  Busy(
      Tr(L"Restore Backup"),
      [file = file, restore = restore, user = user, library = library] {
        if (!vw::ReadBackupFile(file, restore->theirs, restore->error)) return;
        restore->missing = vw::ResolveSongs(restore->theirs, *library);
        vw::CaptureBackup(*user, *library, restore->mine);
      },
      [restore] {
        if (!restore->error.empty()) {
          vw::Log("restore: {}", restore->error);
          H()->showToast(Tr(L"That file is not a Vaporwave backup, or it is damaged."));
          return;
        }
        H()->showPopup(std::make_shared<RestoreCard>(restore), {.x = -1, .y = -1}, true);
      });
}

}  // namespace cr
