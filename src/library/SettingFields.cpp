// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// Every setting as a readable name and value. Capture, the XML file and merging all use this one
// table, so a new setting is added here and nowhere else.
#include "library/Backup.h"
#include "util/I18n.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <functional>
#include <iterator>
#include <sstream>

namespace vw {
namespace {

struct Field {
  std::string name;
  std::function<std::string(const Settings&)> get;
  std::function<void(Settings&, const std::string&)> set;
};

bool Number(const std::string& text, float& out, float low, float high) {
  float value = 0;
  auto const* const end = text.data() + text.size();
  auto const result = std::from_chars(text.data(), end, value);
  if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value)) return false;
  out = std::clamp(value, low, high);
  return true;
}

std::vector<std::string> Words(const std::string& text) {
  std::istringstream in(text);
  std::vector<std::string> words;
  for (std::string word; in >> word;)
    words.push_back(word);
  return words;
}

std::string Text(float value) {
  return std::format("{:.4g}", value);
}

void AddFlag(std::vector<Field>& out, std::string name, const std::function<bool&(Settings&)>& at) {
  out.push_back({.name = std::move(name),
                 .get =
                     [at = at](const Settings& s) {
                       Settings copy = s;  // the accessor hands out a writable reference
                       return std::string(at(copy) ? "Yes" : "No");
                     },
                 .set =
                     [at](Settings& s, const std::string& v) {
                       if (v == "Yes" || v == "No") at(s) = v == "Yes";
                     }});
}

// `scale` is what the file shows per unit: volume 0.85 is written as 85.
void AddNumber(std::vector<Field>& out, std::string name, float Settings::* member, float scale,
               float low, float high) {
  out.push_back({.name = std::move(name),
                 .get = [member, scale](const Settings& s) { return Text(s.*member * scale); },
                 .set =
                     [member, scale, low, high](Settings& s, const std::string& v) {
                       float value = 0;
                       if (Number(v, value, low * scale, high * scale)) s.*member = value / scale;
                     }});
}

void AddChoice(std::vector<Field>& out, std::string name, const std::function<int&(Settings&)>& at,
               const std::vector<std::string>& choices) {
  out.push_back({.name = std::move(name),
                 .get =
                     [at = at, choices = choices](const Settings& s) {
                       Settings copy = s;
                       int const i = at(copy);
                       return choices[static_cast<size_t>(
                           std::clamp(i, 0, static_cast<int>(choices.size()) - 1))];
                     },
                 .set =
                     [at = at, choices = choices](Settings& s, const std::string& v) {
                       auto const found = std::ranges::find(choices, v);
                       if (found != choices.end())
                         at(s) = static_cast<int>(found - choices.begin());
                     }});
}

void AddColour(std::vector<Field>& out, std::string name, int mode) {
  out.push_back(
      {.name = std::move(name),
       .get =
           [mode](const Settings& s) {
             std::string hex = "#";
             for (float const part : s.customRgb[mode])
               hex += std::format("{:02X}", std::lround(std::clamp(part, 0.f, 1.f) * 255));
             return hex;
           },
       .set =
           [mode](Settings& s, const std::string& v) {
             if (v.size() != 7 || v[0] != '#') return;
             unsigned rgb = 0;
             auto const result = std::from_chars(v.data() + 1, v.data() + 7, rgb, 16);
             if (result.ec != std::errc{} || result.ptr != v.data() + 7) return;
             for (int i = 0; i < 3; ++i)
               s.customRgb[mode][i] =
                   static_cast<float>((rgb >> static_cast<uint32_t>(16 - 8 * i)) & 0xFFU) / 255.f;
           }});
}

std::string ViewsText(const VisualizerPreset& p) {
  std::string out = Text(p.bars);
  for (auto const& v : p.views)
    for (float const value :
         {v.height, v.variation, v.rise, v.fall, v.flutter, v.fullness, v.blend, v.width})
      out += " " + Text(value);
  return out;
}

bool ParseViews(const std::string& text, VisualizerPreset& preset) {
  auto const words = Words(text);
  if (words.size() != 17) return false;
  VisualizerPreset p = preset;
  bool ok = Number(words[0], p.bars, 0.25f, 4);
  for (size_t i = 0; i < 2; ++i) {
    auto& v = p.views[i];
    size_t const at = 1 + i * 8;
    ok = ok && Number(words[at], v.height, 20, 200) && Number(words[at + 1], v.variation, .5f, 3) &&
         Number(words[at + 2], v.rise, 0, 300) && Number(words[at + 3], v.fall, 0, 400) &&
         Number(words[at + 4], v.flutter, 0, 100) && Number(words[at + 5], v.fullness, 0, 100) &&
         Number(words[at + 6], v.blend, 0, 150) && Number(words[at + 7], v.width, 0, 8);
  }
  if (ok) preset = p;
  return ok;
}

void AddVisualizer(std::vector<Field>& out) {
  AddFlag(out, "Visualizer", [](Settings& s) -> bool& { return s.visualizer.enabled; });
  AddFlag(out, "VisualizerTuned", [](Settings& s) -> bool& { return s.visualizer.edited; });
  out.push_back({.name = "VisualizerStyle",
                 .get =
                     [](const Settings& s) {
                       return std::string(s.visualizer.selected == VisualizerProfile::Alternative
                                              ? "Alternative"
                                              : "Resonance");
                     },
                 .set =
                     [](Settings& s, const std::string& v) {
                       if (v == "Alternative")
                         s.visualizer.selected = VisualizerProfile::Alternative;
                       if (v == "Resonance") s.visualizer.selected = VisualizerProfile::Resonance;
                     }});
  for (size_t i = 0; i < 2; ++i) {
    std::string const style = i == 0 ? "Resonance" : "Alternative";
    out.push_back({.name = "Visualizer" + style,
                   .get = [i](const Settings& s) { return ViewsText(s.visualizer.profiles[i]); },
                   .set = [i](Settings& s,
                              const std::string& v) { ParseViews(v, s.visualizer.profiles[i]); }});
    out.push_back({.name = "VisualizerUndo" + style,
                   .get =
                       [i](const Settings& s) {
                         return s.visualizer.hasPrevious ? ViewsText(s.visualizer.previous[i])
                                                         : std::string("None");
                       },
                   .set =
                       [i](Settings& s, const std::string& v) {
                         if (ParseViews(v, s.visualizer.previous[i]))
                           s.visualizer.hasPrevious = true;
                       }});
  }
}

// "Ctrl+Shift+32" (Windows key code), "+player" when it only works on Now Playing.
std::string BindingText(const ShortcutBinding& b) {
  std::string const out = std::string(b.ctrl ? "Ctrl+" : "") + (b.shift ? "Shift+" : "") +
                          (b.alt ? "Alt+" : "") + std::to_string(b.key);
  return b.playerOnly ? out + "+player" : out;
}

ShortcutBinding ParseBinding(std::string text) {
  ShortcutBinding b;
  for (std::istringstream in(text); std::getline(in, text, '+');) {
    if (text == "Ctrl")
      b.ctrl = true;
    else if (text == "Shift")
      b.shift = true;
    else if (text == "Alt")
      b.alt = true;
    else if (text == "player")
      b.playerOnly = true;
    else
      std::from_chars(text.data(), text.data() + text.size(), b.key);
  }
  return b;
}

void AddBindings(std::vector<Field>& out) {
  for (size_t action = 0; action < kShortcutActions; ++action)
    out.push_back({.name = std::string("Shortcut.") + ShortcutId(action),
                   .get =
                       [action](const Settings& s) {
                         std::string text;
                         for (auto const& b : s.shortcuts[action])
                           text += (text.empty() ? "" : " ") + BindingText(b);
                         return text.empty() ? std::string("None") : text;
                       },
                   .set =
                       [action](Settings& s, const std::string& v) {
                         std::vector<ShortcutBinding> bindings;
                         for (auto const& word : Words(v)) {
                           auto const b = ParseBinding(word);
                           if (AllowedShortcut(b) && bindings.size() < 3) bindings.push_back(b);
                         }
                         if (!bindings.empty() || v == "None")
                           s.shortcuts[action] = std::move(bindings);
                       }});
  for (size_t command = 0; command < kPadCommands; ++command)
    out.push_back(
        {.name = std::string("Controller.") + PadCommandId(command),
         .get = [command](
                    const Settings& s) { return std::string(PadButtonId(s.padBindings[command])); },
         .set =
             [command](Settings& s, const std::string& v) {
               // a swap, so every command keeps exactly one button
               for (size_t button = 0; button < kPadButtons; ++button)
                 if (v == PadButtonId(button))
                   RebindPad(s.padBindings, static_cast<PadCommand>(command),
                             static_cast<PadButton>(button));
             }});
}

std::vector<Field> BuildFields() {
  std::vector<Field> out;
  AddChoice(out, "Theme", [](Settings& s) -> int& { return s.appearance; },
            {"System", "Light", "Dark"});
  std::vector<std::string> const kinds{"Default", "Vaporwave", "Custom"};
  AddChoice(out, "LightColours", [](Settings& s) -> int& { return s.colorKind[0]; }, kinds);
  AddChoice(out, "DarkColours", [](Settings& s) -> int& { return s.colorKind[1]; }, kinds);
  AddColour(out, "LightCustomColour", 0);
  AddColour(out, "DarkCustomColour", 1);
  AddFlag(out, "ArtworkColours", [](Settings& s) -> bool& { return s.artColors; });
  AddFlag(out, "PlayerBarArtworkColours", [](Settings& s) -> bool& { return s.barArtColors; });
  AddFlag(out, "SkipIntro", [](Settings& s) -> bool& { return s.skipSplash; });
  out.push_back({.name = "Language",
                 .get = [](const Settings& s) { return s.language; },
                 .set =
                     [](Settings& s, const std::string& v) {
                       if (LanguageIndex(v) >= 0) s.language = v;
                     }});
  out.push_back({.name = "ArtworkCacheMB",
                 .get = [](const Settings& s) { return std::to_string(s.artworkCacheMiB); },
                 .set =
                     [](Settings& s, const std::string& v) {
                       uint64_t value = 0;
                       auto const result = std::from_chars(v.data(), v.data() + v.size(), value);
                       if (result.ec == std::errc{})
                         s.artworkCacheMiB = std::min<uint64_t>(value, 1048576);
                     }});
  AddNumber(out, "Volume", &Settings::volume, 100, 0, 1);
  AddNumber(out, "Speed", &Settings::speed, 1, 0.5f, 2);
  AddNumber(out, "Pitch", &Settings::pitch, 1, 0.5f, 1.5f);
  AddFlag(out, "LinkSpeedAndPitch", [](Settings& s) -> bool& { return s.linkSpeedPitch; });
  AddFlag(out, "Shuffle", [](Settings& s) -> bool& { return s.shuffle; });
  AddChoice(out, "Repeat", [](Settings& s) -> int& { return s.repeatMode; }, {"Off", "All", "One"});
  for (size_t i = 0; i < Settings{}.tempoPresets.size(); ++i)
    out.push_back({.name = std::format("SpeedPreset{}", i + 1),
                   .get =
                       [i](const Settings& s) {
                         return Text(s.tempoPresets[i].speed) + " " + Text(s.tempoPresets[i].pitch);
                       },
                   .set =
                       [i](Settings& s, const std::string& v) {
                         auto const words = Words(v);
                         Settings::TempoPreset p;
                         if (words.size() == 2 && Number(words[0], p.speed, 0.5f, 2) &&
                             Number(words[1], p.pitch, 0.5f, 1.5f))
                           s.tempoPresets[i] = p;
                       }});
  AddFlag(out, "Equalizer", [](Settings& s) -> bool& { return s.eqEnabled; });
  out.push_back({.name = "EqualizerBands",
                 .get =
                     [](const Settings& s) {
                       std::string text;
                       for (float const gain : s.eqGains)
                         text += (text.empty() ? "" : " ") + Text(gain);
                       return text;
                     },
                 .set =
                     [](Settings& s, const std::string& v) {
                       auto const words = Words(v);
                       for (size_t i = 0; i < s.eqGains.size() && i < words.size(); ++i)
                         Number(words[i], s.eqGains[i], -12, 12);
                     }});
  AddFlag(out, "VisualizerPanelOpen", [](Settings& s) -> bool& { return s.fxVisualizerExpanded; });
  AddFlag(out, "VisualizerGradients", [](Settings& s) -> bool& { return s.visualizerGradients; });
  AddVisualizer(out);
  AddBindings(out);
  return out;
}

const std::vector<Field>& Fields() {
  static const std::vector<Field> fields = BuildFields();
  return fields;
}

}  // namespace

std::vector<std::pair<std::string, std::string>> CaptureSettings(const Settings& settings) {
  std::vector<std::pair<std::string, std::string>> out;
  std::ranges::transform(Fields(), std::back_inserter(out), [&](auto const& field) {
    return std::pair<std::string, std::string>{field.name, field.get(settings)};
  });
  return out;
}

void ApplySetting(Settings& settings, const std::string& name, const std::string& value) {
  auto const found = std::ranges::find(Fields(), name, &Field::name);
  if (found != Fields().end()) found->set(settings, value);
}

}  // namespace vw
