// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "library/UserData.h"

#include "json/json.hpp"
#include "library/VisualizerJson.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <ranges>
#include <thread>
#include <utility>

namespace vw {

namespace fs = std::filesystem;
using nlohmann::json;

int64_t UserData::nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

namespace {

fs::path StatePath() {
  return AppDataDir() / L"state.json";
}

// A name no earlier damaged file has: state.json.broken, then .broken.2, .broken.3 ...
fs::path BrokenCopyPath() {
  fs::path const first = AppDataDir() / L"state.json.broken";
  fs::path path = first;
  std::error_code ec;
  for (int n = 2; fs::exists(path, ec); ++n) {
    path = first;
    path += L"." + std::to_wstring(n);
  }
  return path;
}

}  // namespace

void UserData::load() {
  std::ifstream f(StatePath(), std::ios::binary);
  std::error_code missing;
  // an antivirus or backup program holding the file usually lets go within moments
  for (int attempt = 0; !f && attempt < 10 && fs::exists(StatePath(), missing); ++attempt) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    f.open(StatePath(), std::ios::binary);
  }
  if (!f) {
    m_saveBlocked = fs::exists(StatePath(), missing);
    if (m_saveBlocked) {
      Log("state.json is in use and cannot be read; nothing will be saved this session");
      settings.skipSplash = true;  // let the warning be seen at once
    }
    return;
  }
  try {
    json j = json::parse(f);
    // An existing pre-marker state belongs to an established user. Preserve their choices.
    m_startupInitialized = j.value("startupInitialized", true);
    if (j.contains("settings")) {
      const json& s = j["settings"];
      Settings& st = settings;
      if (s.contains("appearance")) {
        st.appearance = std::clamp(s.value("appearance", st.appearance), 0, 2);
        for (int m = 0; m < 2; ++m) {
          st.colorKind[m] = std::clamp(
              s.value((m != 0) ? "colorKindDark" : "colorKindLight", st.colorKind[m]), 0, 2);
          const char* key = (m != 0) ? "customDark" : "customLight";
          if (s.contains(key) && s[key].is_array() && s[key].size() == 3)
            for (int i = 0; i < 3; ++i)
              st.customRgb[m][i] = s[key][i].get<float>();
        }
      } else if (s.contains("themeMode")) {
        // settings from before System / Light / Dark: Neon, Dark, OLED, Light, Custom
        int const old = s.value("themeMode", 0);
        float acc[3] = {st.customRgb[1][0], st.customRgb[1][1], st.customRgb[1][2]};
        if (s.contains("customAccent") && s["customAccent"].is_array() &&
            s["customAccent"].size() == 3)
          for (int i = 0; i < 3; ++i)
            acc[i] = s["customAccent"][i].get<float>();
        bool const light = old == 3 || (old == 4 && s.value("customLight", false));
        st.appearance = light ? 1 : 2;
        int const m = light ? 0 : 1;
        if (old == 0)
          st.colorKind[1] = 1;                        // Neon
        else if (old == 1 || old == 2 || old == 4) {  // Dark / OLED / Custom used the picked colour
          st.colorKind[m] = 2;
          for (int i = 0; i < 3; ++i)
            st.customRgb[m][i] = acc[i];
        }
      }
      st.artColors = s.value("artColors", st.artColors);
      st.barArtColors = s.value("barArtColors", st.barArtColors);
      st.skipSplash = s.value("skipSplash", st.skipSplash);
      if (const std::string language = s.value("language", st.language);
          LanguageIndex(language) >= 0)
        st.language = language;  // an unknown code keeps English
      st.artworkCacheMiB = static_cast<uint64_t>(
          std::clamp(s.value("artworkCacheMiB", int64_t{0}), int64_t{0}, int64_t{1048576}));
      st.volume = s.value("volume", st.volume);
      st.speed = s.value("speed", st.speed);
      st.pitch = s.value("pitch", st.pitch);
      st.linkSpeedPitch = s.value("linkSpeedPitch", st.linkSpeedPitch);
      st.fxVisualizerExpanded = s.value("fxVisualizerExpanded", st.fxVisualizerExpanded);
      st.visualizerGradients = s.value("visualizerGradients", st.visualizerGradients);
      if (s.contains("visualizer")) LoadVisualizer(s["visualizer"], st.visualizer);
      if (s.contains("tempoPresets") && s["tempoPresets"].is_array()) {
        auto const& saved = s["tempoPresets"];
        for (size_t i = 0; i < st.tempoPresets.size() && i < saved.size(); ++i) {
          if (!saved[i].is_object()) continue;
          auto const read = [&](const char* key, float fallback, float maximum) {
            if (!saved[i].contains(key) || !saved[i][key].is_number()) return fallback;
            float const value = saved[i][key].get<float>();
            return std::isfinite(value) ? std::clamp(value, 0.5f, maximum) : fallback;
          };
          st.tempoPresets[i].speed = read("speed", st.tempoPresets[i].speed, 2.0f);
          st.tempoPresets[i].pitch = read("pitch", st.tempoPresets[i].pitch, 1.5f);
        }
      }
      st.eqEnabled = s.value("eqEnabled", st.eqEnabled);
      if (s.contains("eqGains") && s["eqGains"].is_array())
        for (size_t i = 0; i < st.eqGains.size() && i < s["eqGains"].size(); ++i)
          st.eqGains[i] = s["eqGains"][i].get<float>();
      if (s.contains("eqPresets") && s["eqPresets"].is_array())
        for (const auto& entry : s["eqPresets"]) {
          if (!entry.is_object() || !entry.contains("gains") || !entry["gains"].is_array())
            continue;
          EqUserPreset preset;
          preset.name = entry.value("name", std::string{});
          for (size_t i = 0; i < preset.gains.size() && i < entry["gains"].size(); ++i)
            preset.gains[i] = std::clamp(entry["gains"][i].get<float>(), -12.0f, 12.0f);
          if (!preset.name.empty() && st.eqPresets.size() < 24)
            st.eqPresets.push_back(std::move(preset));
        }
      st.repeatMode = s.value("repeatMode", st.repeatMode);
      st.shuffle = s.value("shuffle", st.shuffle);
      if (s.contains("shortcuts") && s["shortcuts"].is_object()) {
        const auto& saved = s["shortcuts"];
        for (size_t action = 0; action < kShortcutActions; ++action) {
          const auto found = saved.find(ShortcutId(action));
          if (found == saved.end() || !found->is_array()) continue;
          std::vector<ShortcutBinding> bindings;
          for (const auto& entry : *found) {
            if (!entry.is_object()) continue;
            ShortcutBinding const binding{.key = entry.value("key", uint32_t{0}),
                                          .ctrl = entry.value("ctrl", false),
                                          .shift = entry.value("shift", false),
                                          .alt = entry.value("alt", false),
                                          .playerOnly = entry.value("playerOnly", false)};
            if (AllowedShortcut(binding) && bindings.size() < 3) bindings.push_back(binding);
          }
          st.shortcuts[action] = std::move(bindings);
        }
      }
      if (s.contains("padBindings") && s["padBindings"].is_object()) {
        PadBindings loaded = st.padBindings;
        for (size_t command = 0; command < kPadCommands; ++command) {
          const auto found = s["padBindings"].find(PadCommandId(command));
          if (found == s["padBindings"].end() || !found->is_string()) continue;
          const std::string name = found->get<std::string>();
          for (size_t button = 0; button < kPadButtons; ++button)
            if (name == PadButtonId(button)) loaded[command] = static_cast<uint8_t>(button);
        }
        if (PadBindingsValid(loaded)) st.padBindings = loaded;  // a damaged map keeps the defaults
      }
      if (s.contains("folders")) st.folders = s["folders"].get<std::vector<std::string>>();
      st.lastTrackId = s.value("lastTrackId", static_cast<uint64_t>(0));
      st.lastPositionSec = s.value("lastPositionSec", 0.0);
      st.lastTrackPath = s.value("lastTrackPath", "");
    }
    if (j.contains("favourites"))
      std::ranges::transform(j["favourites"], std::inserter(favourites, favourites.end()),
                             [](const json& value) { return value.get<TrackId>(); });
    if (j.contains("playlists"))
      for (const auto& p : j["playlists"]) {
        Playlist pl;
        pl.id = p.value("id", static_cast<uint64_t>(0));
        pl.name = p.value("name", "Playlist");
        pl.coverTrack = p.value("cover", static_cast<uint64_t>(0));
        pl.customArt = p.value("art", std::string());
        if (p.contains("tracks")) pl.tracks = p["tracks"].get<std::vector<TrackId>>();
        if (pl.id != 0u) playlists.push_back(std::move(pl));
      }
    if (j.contains("stats"))
      for (const auto& s : j["stats"]) {
        PlayStat ps;
        ps.count = s.value("c", 0);
        ps.last = s.value("l", static_cast<int64_t>(0));
        stats[s.value("id", static_cast<uint64_t>(0))] = ps;
      }
    if (j.contains("recents"))
      for (const auto& r : j["recents"]) {
        RecentFile rf;
        rf.path = r.value("path", "");
        rf.title = r.value("title", "");
        rf.openedAt = r.value("at", static_cast<int64_t>(0));
        rf.sizeBytes = r.value("size", static_cast<uint64_t>(0));
        if (!rf.path.empty()) recents.push_back(std::move(rf));
      }
    if (j.contains("searchHistory")) {
      auto const history = j["searchHistory"].get<std::vector<std::string>>();
      // Insert oldest first so trimming and case-insensitive deduplication retain recency.
      for (const auto& it : std::views::reverse(history))
        addSearchHistory(it);
    }
  } catch (const std::exception& e) {
    Log("state.json unreadable ({}); starting with defaults", e.what());
    // Keep the broken file around for inspection instead of silently overwriting it.
    f.close();  // Windows cannot rename the file while this input stream holds it open.
    std::error_code ec;
    fs::rename(StatePath(), BrokenCopyPath(), ec);
  }
}

void UserData::save() {
  if (m_saveBlocked) return;
  json j;
  j["startupInitialized"] = m_startupInitialized;
  json s;
  const Settings& st = settings;
  s["appearance"] = st.appearance;
  s["colorKindLight"] = st.colorKind[0];
  s["colorKindDark"] = st.colorKind[1];
  s["customLight"] = {st.customRgb[0][0], st.customRgb[0][1], st.customRgb[0][2]};
  s["customDark"] = {st.customRgb[1][0], st.customRgb[1][1], st.customRgb[1][2]};
  s["artColors"] = st.artColors;
  s["barArtColors"] = st.barArtColors;
  s["skipSplash"] = st.skipSplash;
  s["language"] = st.language;
  s["artworkCacheMiB"] = st.artworkCacheMiB;
  s["volume"] = st.volume;
  s["speed"] = st.speed;
  s["pitch"] = st.pitch;
  s["linkSpeedPitch"] = st.linkSpeedPitch;
  s["fxVisualizerExpanded"] = st.fxVisualizerExpanded;
  s["visualizerGradients"] = st.visualizerGradients;
  s["visualizer"] = SaveVisualizer(st.visualizer);
  s["tempoPresets"] = json::array();
  for (auto const& preset : st.tempoPresets)
    s["tempoPresets"].push_back({{"speed", preset.speed}, {"pitch", preset.pitch}});
  s["eqEnabled"] = st.eqEnabled;
  s["eqGains"] = st.eqGains;
  s["eqPresets"] = json::array();
  for (const auto& preset : st.eqPresets)
    s["eqPresets"].push_back({{"name", preset.name}, {"gains", preset.gains}});
  s["repeatMode"] = st.repeatMode;
  s["shuffle"] = st.shuffle;
  s["shortcuts"] = json::object();
  for (size_t action = 0; action < kShortcutActions; ++action) {
    auto& bindings = s["shortcuts"][ShortcutId(action)];
    bindings = json::array();
    for (const auto& b : st.shortcuts[action])
      bindings.push_back({{"key", b.key},
                          {"ctrl", b.ctrl},
                          {"shift", b.shift},
                          {"alt", b.alt},
                          {"playerOnly", b.playerOnly}});
  }
  s["padBindings"] = json::object();
  for (size_t command = 0; command < kPadCommands; ++command)
    s["padBindings"][PadCommandId(command)] = PadButtonId(st.padBindings[command]);
  s["folders"] = st.folders;
  s["lastTrackId"] = st.lastTrackId;
  s["lastPositionSec"] = st.lastPositionSec;
  s["lastTrackPath"] = st.lastTrackPath;
  j["settings"] = s;
  j["favourites"] = json::array();
  for (TrackId const id : favourites)
    j["favourites"].push_back(id);
  j["playlists"] = json::array();
  for (const Playlist& p : playlists) {
    json pj;
    pj["id"] = p.id;
    pj["name"] = p.name;
    pj["cover"] = p.coverTrack;
    pj["art"] = p.customArt;
    pj["tracks"] = p.tracks;
    j["playlists"].push_back(pj);
  }
  j["stats"] = json::array();
  for (auto& [id, ps] : stats)
    j["stats"].push_back({{"id", id}, {"c", ps.count}, {"l", ps.last}});
  j["recents"] = json::array();
  for (const RecentFile& r : recents)
    j["recents"].push_back(
        {{"path", r.path}, {"title", r.title}, {"at", r.openedAt}, {"size", r.sizeBytes}});
  j["searchHistory"] = searchHistory;

  fs::path const tmp = AppDataDir() / L"state.json.tmp";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) {
      Log("cannot write state");
      return;
    }
    // a stray bad byte is replaced; it must never stop the save (or end the program)
    f << j.dump(1, ' ', false, json::error_handler_t::replace);
    f.flush();
    if (!f) {
      Log("cannot finish writing state.json");
      return;
    }
  }
  if (MoveFileExW(tmp.c_str(), StatePath().c_str(), DWORD{MOVEFILE_REPLACE_EXISTING}) == 0) {
    Log("cannot replace state.json");
    return;
  }
  m_dirty = false;
}

void UserData::flushIfDue() {
  if (m_dirty && nowMs() - m_dirtySince > 1500) save();
}

void UserData::initializeFirstLaunch() {
  if (m_startupInitialized || m_saveBlocked) return;
  m_startupInitialized = true;
  m_firstLaunchIntro = true;
  settings.skipSplash = true;
  if (settings.folders.empty()) {
    PWSTR music = nullptr;
    // Respect redirection without creating a folder. The scanner tolerates offline/missing roots.
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Music, KF_FLAG_DONT_VERIFY, nullptr, &music)))
      settings.folders.push_back(Narrow(music));
    else
      Log("start-up: Windows Music folder is unavailable");
    CoTaskMemFree(music);
  }
  markDirty();
  save();  // Don't rely on surviving the delayed settings flush for the next launch.
}

}  // namespace vw
