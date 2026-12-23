// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/EqUserPresets.h"

#include "core/App.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cr {

namespace {

constexpr size_t kMaxPresets = 24;
constexpr size_t kMaxNameLength = 40;

std::vector<vw::EqUserPreset>& Saved() {
  return Ctl().user.settings.eqPresets;
}

bool Same(const EqGains& a, const EqGains& b) {
  for (size_t i = 0; i < a.size(); ++i)
    if (std::abs(a[i] - b[i]) >= 0.05f) return false;
  return true;
}

// the saved preset that matches `gains`, or -1
int Matching(const EqGains& gains) {
  for (size_t i = 0; i < Saved().size(); ++i)
    if (Same(Saved()[i].gains, gains)) return static_cast<int>(i);
  return -1;
}

std::string Clean(const std::wstring& typed) {
  std::wstring text = typed;
  while (!text.empty() && text.back() == L' ')
    text.pop_back();
  size_t start = 0;
  while (start < text.size() && text[start] == L' ')
    ++start;
  text = text.substr(start);
  if (text.size() > kMaxNameLength) text.resize(kMaxNameLength);
  return vw::Narrow(text);
}

vw::EqUserPreset* Named(const std::string& name) {
  auto& saved = Saved();
  auto const at = std::ranges::find(saved, name, &vw::EqUserPreset::name);
  return at == saved.end() ? nullptr : &*at;
}

void Save(const std::wstring& typed, const EqGains& gains) {
  std::string const name = Clean(typed);
  if (name.empty()) return;
  if (vw::EqUserPreset* same = Named(name)) {
    same->gains = gains;  // the same name: replaced
  } else if (Saved().size() < kMaxPresets) {
    Saved().push_back(vw::EqUserPreset{.name = name, .gains = gains});
  }
  Ctl().user.markDirty();
}

void Rename(const std::string& from, const std::wstring& typed) {
  std::string const name = Clean(typed);
  vw::EqUserPreset* preset = Named(from);
  if (name.empty() || preset == nullptr || (name != from && Named(name) != nullptr)) return;
  preset->name = name;
  Ctl().user.markDirty();
}

void Delete(const std::string& name) {
  std::erase_if(Saved(), [&](const vw::EqUserPreset& p) { return p.name == name; });
  Ctl().user.markDirty();
}

}  // namespace

std::wstring EqPresetName(const EqGains& gains) {
  int const matching = Matching(gains);
  return matching < 0 ? L"" : Wide(Saved()[static_cast<size_t>(matching)].name);
}

void ShowEqPresetMenu(Point at, const EqGains& current,
                      const std::function<void(const EqGains&)>& apply) {
  std::vector<MenuItem> items;
  int const matching = Matching(current);
  for (size_t i = 0; i < Saved().size(); ++i) {
    MenuItem item;
    item.label = Wide(Saved()[i].name);
    item.checked = std::cmp_equal(i, matching);
    item.onClick = [apply, gains = Saved()[i].gains] { apply(gains); };
    items.push_back(std::move(item));
  }
  if (!items.empty()) {
    MenuItem line;
    line.separator = true;
    items.push_back(std::move(line));
  }
  MenuItem save;
  save.label = Tr(L"Save current sound as...");
  save.enabled = Saved().size() < kMaxPresets;
  save.onClick = [current] {
    ShowTextDialog(Tr(L"Save Preset"), Tr(L"Preset Name"), L"", Tr(L"Save"),
                   [current](const std::wstring& typed) { Save(typed, current); });
  };
  items.push_back(std::move(save));
  if (matching >= 0) {
    std::string const name = Saved()[static_cast<size_t>(matching)].name;
    MenuItem rename;
    rename.label = Fmt(L"Rename \"{}\"...", Wide(name));
    rename.onClick = [name = name] {
      ShowTextDialog(Tr(L"Rename Preset"), Tr(L"Preset Name"), Wide(name), Tr(L"Rename"),
                     [name = name](const std::wstring& typed) { Rename(name, typed); });
    };
    items.push_back(std::move(rename));
    MenuItem remove;
    remove.label = Fmt(L"Delete \"{}\"", Wide(name));
    remove.onClick = [name = name] {
      DialogButton const yes{
          .label = Tr(L"Delete"), .primary = true, .onClick = [name = name] { Delete(name); }};
      ShowDialog(Tr(L"Delete Preset"), Fmt(L"Delete \"{}\"?", Wide(name)),
                 {DialogButton{.label = Tr(L"Cancel"), .primary = false, .onClick = nullptr}, yes});
    };
    items.push_back(std::move(remove));
  }
  ShowMenu(items, at);
}

}  // namespace cr
