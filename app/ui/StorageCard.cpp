// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/StorageCard.h"

#include "core/App.h"
#include "gfx/CoverDiskCache.h"
#include "gfx/StorageUsage.h"
#include "ui/StorageView.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <future>
#include <utility>

namespace cr {
namespace {
struct Measurement {
  StorageUsage usage;
  bool ok = true;
  int operation = 0;
};
class StorageCard : public Panel {
 public:
  StorageCard() : Panel(true) {
    padding = Insets(22, 18, 22, 20);
    spacing = 12;
    cross = Align::Stretch;
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Artwork Cache");
    add(SectionHead(L"\xE7F1", Tr(L"Artwork Cache")));
    m_usage = std::make_shared<StorageUsageView>();
    m_usage->a11y.role = Role::Image;
    m_usage->a11y.name = Tr(L"Cached artwork size");
    auto const row = std::make_shared<Stack>(false);
    row->spacing = 16;
    row->cross = Align::Center;
    m_usage->flex = 1;
    row->add(m_usage);
    auto const actions = std::make_shared<Stack>(false);
    actions->spacing = 8;
    actions->cross = Align::Center;
    m_limit = std::make_shared<Button>(L"", [this] { showLimits(); });
    m_limit->tooltip = Tr(L"Choose the maximum artwork cache stored on disk");
    actions->add(m_limit);
    m_clear = std::make_shared<Button>(Tr(L"Clear Cache"), [this] {
      auto const weak = weak_from_this();
      ShowDialog(Tr(L"Clear artwork cache?"),
                 Tr(L"Cached artwork will be rebuilt as you browse. Your music, library, playlists "
                    L"and settings are kept."),
                 {{.label = Tr(L"Cancel"), .primary = false, .onClick = nullptr},
                  {.label = Tr(L"Clear Cache"), .primary = true, .onClick = [weak] {
                     if (auto const card = weak.lock()) dynamic_cast<StorageCard&>(*card).start(2);
                   }}});
    });
    m_clear->a11y.name = Tr(L"Clear Cache");
    m_clear->tooltip = Tr(L"Clear cached artwork; keep your music, playlists and settings");
    actions->add(m_clear);
    row->add(actions);
    add(row);
    updateLimit();
    start(0);
  }
  void tick() {
    if (m_pending.valid()) {
      if (m_pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
      auto const result = m_pending.get();
      m_usage->usage = result.usage;
      m_usage->measured = true;
      m_usage->a11y.description =
          result.usage.complete ? Fmt(L"{} cached artwork", StorageSize(result.usage.bytes[0]))
                                : Fmt(L"{} cached artwork. Some data is unavailable.",
                                      StorageSize(result.usage.bytes[0]));
      if (result.operation >= 2) {
        if (result.operation == 2) H()->images().clear();
        auto const success = Tr(L"All artwork cache cleared");
        H()->showToast(result.ok ? success
                                 : Tr(L"Some cache files could not be cleared. Try again."));
      }
      m_clear->setEnabled(true);
      m_limit->setEnabled(true);
      m_next = NowMs() + 5000;
      invalidate();
    } else if (NowMs() >= m_next) {
      start(0);
    }
  }

 private:
  void updateLimit() {
    auto const mib = Ctl().user.settings.artworkCacheMiB;
    m_limit->setLabel(mib == 0 ? Tr(L"Cache: Unlimited")
                               : Fmt(L"Cache: {}", StorageSize(mib << 20U)));
  }
  void showLimits() {
    std::vector<MenuItem> items;
    for (uint64_t const mib :
         {uint64_t{0}, 128ull, 256ull, 512ull, 1024ull, 2048ull, 5120ull, 10240ull}) {
      MenuItem item;
      item.label = mib == 0 ? Tr(L"Unlimited") : StorageSize(mib << 20U);
      item.checked = Ctl().user.settings.artworkCacheMiB == mib;
      item.onClick = [this, mib] {
        Ctl().user.settings.artworkCacheMiB = mib;
        Ctl().user.markDirty();
        CoverDiskSetLimit(mib << 20U);
        updateLimit();
        start(1);
      };
      items.push_back(std::move(item));
    }
    ShowMenu(items, m_limit->toWindow(Point{.y = m_limit->bounds().h + 4}));
  }
  void start(int operation) {
    if (m_pending.valid()) return;
    m_clear->setEnabled(false);
    m_limit->setEnabled(false);
    if (operation == 2) H()->images().clear();
    auto const root = vw::AppDataDir();
    m_pending = std::async(std::launch::async, [root = root, operation = operation] {
      Measurement result;
      result.operation = operation;
      if (operation == 2) result.ok = CoverDiskClear(root / L"cover-cache");
      if (operation == 1) CoverDiskTrim(root / L"cover-cache");
      result.usage = ReadStorageUsage(root);
      return result;
    });
  }
  std::shared_ptr<StorageUsageView> m_usage;
  std::shared_ptr<Button> m_limit, m_clear;
  std::future<Measurement> m_pending;
  double m_next = 0;
};
}  // namespace
std::shared_ptr<Panel> MakeStorageCard() {
  return std::make_shared<StorageCard>();
}
void TickStorageCard(Panel& card) {
  dynamic_cast<StorageCard&>(card).tick();
}
}  // namespace cr
