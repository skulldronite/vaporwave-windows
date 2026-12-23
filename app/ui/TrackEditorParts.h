// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The scrolling form and the Save button of the track editor.
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace cr::editor_detail {

class EditorBody : public Widget {
 public:
  std::shared_ptr<Stack> art = std::make_shared<Stack>(true);
  std::shared_ptr<Stack> fields = std::make_shared<Stack>(true);
  EditorBody() {
    art->cross = fields->cross = Align::Stretch;
    art->spacing = 10;
    fields->spacing = 12;
    add(art);
    add(fields);
  }
  Size measure(Size avail) override {
    bool const wide = avail.w >= 570;
    auto const a = art->desired({.w = 180, .h = 1e6f});
    auto const f = fields->desired({.w = wide ? avail.w - 216 : avail.w - 8, .h = 1e6f});
    return {.w = avail.w, .h = wide ? std::max(a.h, f.h) : a.h + 20 + f.h};
  }
  void arrange(Rect r) override {
    m_bounds = r;
    bool const wide = r.w >= 570;
    auto const a = art->desired({.w = 180, .h = 1e6f});
    art->arrange({.x = wide ? 0.0f : (r.w - 180) / 2, .y = 0, .w = 180, .h = a.h});
    fields->arrange({.x = wide ? 208.0f : 0.0f,
                     .y = wide ? 0.0f : a.h + 20,
                     .w = wide ? r.w - 216 : r.w - 8,
                     .h = wide ? r.h : r.h - a.h - 20});
  }
};

class EditorSaveButton : public IconButton {
 public:
  explicit EditorSaveButton(std::function<void()> action)
      : IconButton(L"\xE74E", 16, 32, std::move(action), false, L"Segoe Fluent Icons") {}
  void setSaving(bool saving) {
    m_saving = saving;
    invalidate();
  }

 protected:
  void paintGlyph(Painter& painter, Rect rect, Color ink) override {
    if (!m_saving) {
      IconButton::paintGlyph(painter, rect, ink);
      return;
    }
    auto const phase = static_cast<float>(std::fmod(FrameTimeMs(), 900.0) / 900.0);
    for (int i = 0; i < 8; ++i) {
      float const angle = (phase + static_cast<float>(i) / 8) * 6.2831853f;
      painter.fillRound({.x = rect.w / 2 + std::cos(angle) * 7 - 1.2f,
                         .y = rect.h / 2 + std::sin(angle) * 7 - 1.2f,
                         .w = 2.4f,
                         .h = 2.4f},
                        1.2f, WithAlpha(Pal().text, 0.2f + static_cast<float>(i) * 0.1f));
    }
    invalidate();
  }

 private:
  bool m_saving = false;
};

}  // namespace cr::editor_detail
