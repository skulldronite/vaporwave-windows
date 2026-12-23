// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "ui/PathGeometry.h"
#include "ui/Widget.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace cr {
class ExportWaveform : public Widget {
 public:
  ExportWaveform() {
    focusable = true;
    height = 164;
    a11y.role = Role::Pane;
    a11y.name = Tr(L"Trim Waveform");
    tooltip = Tr(L"Left-click to seek. Hold right-click and drag to pan when zoomed in.");
  }
  std::vector<float> peaks, energy;
  void setEnvelope(std::vector<float> newPeaks, std::vector<float> newEnergy) {
    bool const first = peaks.empty();
    peaks = std::move(newPeaks);
    energy = std::move(newEnergy);
    m_peakPath.Reset();
    m_bodyPath.Reset();
    if (first && !peaks.empty()) {
      m_wavePresence.set(0);
      m_wavePresence.animateTo(1, 180);
    }
    invalidate();
  }
  double duration = 1, start = 0, end = 1, position = 0;
  bool enabled = true, trimming = false;
  double zoom = 1;
  std::function<void(double, double)> changed;
  std::function<void(double)> seek;
  double viewStart() const { return m_view.value(); }
  void setZoom(double value) {
    zoom = value;
    m_manualView = false;
    m_span.animateTo(static_cast<float>(duration / zoom), 280);
    m_view.animateTo(static_cast<float>(std::clamp(position - duration / zoom / 2, 0.0,
                                                   duration - duration / zoom)),
                     280);
    invalidate();
  }
  void paint(Painter& p) override {
    auto const r = localBounds();
    if (!m_initialized) {
      m_span.set(static_cast<float>(duration / zoom));
      m_initialized = true;
    }
    if ((m_drag == 0) && !m_manualView && !m_span.moving() && !m_view.moving()) {
      double const span = m_span.value();
      if (position < m_view.value() || position > m_view.value() + span)
        m_view.animateTo(static_cast<float>(std::clamp(position - span / 2, 0.0, duration - span)),
                         240);
    }
    double const span = m_span.value();
    double const origin = (m_drag != 0) ? m_origin : m_view.value();
    if (m_span.moving() || m_view.moving()) invalidate();
    float const trimTarget = trimming ? 1.0f : 0.0f;
    if (m_trim.target() != trimTarget) m_trim.animateTo(trimTarget, 240);
    float const trim = m_trim.value();
    if (m_trim.moving()) invalidate();
    float const scale = r.w / static_cast<float>(std::max(.001, span));
    float const bottom = r.h - 30;
    p.fillRound({.x = 0, .y = 20, .w = r.w, .h = bottom - 20}, 10, Pal().high);
    auto const xAt = [&](double t) { return static_cast<float>(t - origin) * scale; };
    float const a = std::clamp(xAt(start), 0.0f, r.w);
    float const b = std::clamp(xAt(end), 0.0f, r.w);
    if (trim > .001f)
      p.fillRect({.x = a, .y = 20, .w = b - a, .h = bottom - 20},
                 WithAlpha(Pal().primaryFaint, Pal().primaryFaint.a * trim));
    // Cache device-independent paths: two draws per frame instead of a rectangle
    // and brush change for every pixel while preset sliders are also animating.
    if (!peaks.empty()) {
      if (m_wavePresence.moving()) invalidate();
      p.pushOpacity(m_wavePresence.value(), localBounds());
      if ((m_peakPath == nullptr) || m_cacheOrigin != origin || m_cacheSpan != span ||
          m_cacheWidth != r.w || m_cacheBottom != bottom || m_cacheBins != peaks.size()) {
        std::vector<float> peakHeight, bodyHeight;
        for (int pixel = 0; pixel < static_cast<int>(r.w); ++pixel) {
          double const time = origin + static_cast<double>(pixel) * span / r.w;
          size_t const first =
              std::min(peaks.size() - 1,
                       static_cast<size_t>(time * static_cast<double>(peaks.size()) / duration));
          size_t const last =
              std::min(peaks.size(),
                       std::max(first + 1,
                                static_cast<size_t>((time + span / r.w) *
                                                    static_cast<double>(peaks.size()) / duration)));
          float peak = 0;
          double sum = 0;
          for (size_t i = first; i < last; ++i) {
            peak = std::max(peak, peaks[i]);
            if (i < energy.size()) sum += static_cast<double>(energy[i]) * energy[i];
          }
          peakHeight.push_back(std::max(2.0f, std::min(1.0f, peak) * (bottom - 36)));
          auto const rms = static_cast<float>(std::sqrt(sum / static_cast<double>(last - first)));
          bodyHeight.push_back(std::max(1.0f, std::min(1.0f, rms) * (bottom - 36)));
        }
        auto const shape = [&](const std::vector<float>& heights) {
          std::vector<Point> points;
          points.reserve(heights.size());
          for (size_t i = 0; i < heights.size(); ++i)
            points.push_back({.x = static_cast<float>(i), .y = (bottom + 20 - heights[i]) / 2});
          for (size_t i = heights.size(); i-- > 0;)
            points.push_back({.x = static_cast<float>(i), .y = (bottom + 20 + heights[i]) / 2});
          return MakePolyPath(points, true);
        };
        m_peakPath = shape(peakHeight);
        m_bodyPath = shape(bodyHeight);
        m_cacheOrigin = origin;
        m_cacheSpan = span;
        m_cacheWidth = r.w;
        m_cacheBottom = bottom;
        m_cacheBins = peaks.size();
      }
      p.fillGeometry(m_peakPath.Get(), WithAlpha(Pal().primary, .22f));
      p.fillGeometry(m_bodyPath.Get(), Pal().primary);
      p.popOpacity();
    }
    if (trim > .001f) {
      p.fillRect({.x = 0, .y = 20, .w = a, .h = bottom - 20},
                 WithAlpha(Pal().container, .65f * trim));
      p.fillRect({.x = b, .y = 20, .w = r.w - b, .h = bottom - 20},
                 WithAlpha(Pal().container, .65f * trim));
      for (double const t : {start, end}) {
        float const x = xAt(t);

        p.fillRound({.x = std::clamp(x - 4, 0.0f, r.w - 8), .y = 20, .w = 8, .h = bottom - 20}, 3,
                    WithAlpha(Pal().primary, trim));
      }
    }
    auto const label = [&](const std::wstring& text, float x, float y, float textWidth) {
      TextStyle style;
      style.size = 11;
      style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
      auto const layout = p.text().layout(text, style, textWidth);
      p.drawText(layout.Get(), {.x = x, .y = y}, Pal().textDim);
    };
    for (int i = 0; i <= 4; ++i) {
      double const t = origin + span * i / 4;
      int const seconds = static_cast<int>(t);
      float const x = r.w * static_cast<float>(i) / 4;
      p.fillRect({.x = std::min(x, r.w - 1), .y = bottom, .w = 1, .h = 5}, Pal().textDim);
      label(span < 8 ? std::format(L"{:.1f}s", t)
                     : std::format(L"{}:{:02}", seconds / 60, seconds % 60),
            std::clamp(x - 25, 0.0f, r.w - 50), bottom + 8, 50);
    }
    float const cursor = std::clamp(xAt(position), 0.0f, r.w - 1);
    p.fillRect({.x = cursor, .y = 20, .w = 1.5f, .h = bottom - 20}, Pal().text);
    label(std::format(L"{}:{:02}.{:03}", static_cast<int>(position) / 60,
                      static_cast<int>(position) % 60, static_cast<int>(position * 1000) % 1000),
          std::clamp(cursor - 40, 0.0f, r.w - 80), 0, 80);
  }
  bool pointer(const PointerEvent& e) override {
    if (!enabled) return true;
    if (e.type == PointerEvent::Leave && (m_drag != 0)) {
      m_drag = 0;
      H()->capture(nullptr);
      return true;
    }
    if (e.type == PointerEvent::Down && e.button == 2) {
      m_dragSpan = m_initialized ? m_span.value() : duration / zoom;
      m_panOrigin = m_view.value();
      m_panX = e.pos.x;
      m_span.set(static_cast<float>(m_dragSpan));
      m_view.set(static_cast<float>(m_panOrigin));
      m_origin = m_panOrigin;
      m_drag = 4;
      m_manualView = true;
      H()->capture(this);
      H()->setCursor(IDC_SIZEWE);
      return true;
    }
    if (e.type == PointerEvent::Down && e.button == 1) {
      double const span = m_initialized ? m_span.value() : duration / zoom;
      m_origin =
          m_initialized ? m_view.value() : std::clamp(position - span / 2, 0.0, duration - span);
      m_dragSpan = span;
      double const value =
          std::clamp(e.pos.x / std::max(1.0f, bounds().w), 0.0f, 1.0f) * m_dragSpan + m_origin;
      double const tolerance = m_dragSpan * 14 / std::max(1.0f, bounds().w);
      double const shownStart = std::clamp(start, m_origin, m_origin + m_dragSpan);
      double const shownEnd = std::clamp(end, m_origin, m_origin + m_dragSpan);
      m_drag = 0;
      if (trimming && std::abs(value - shownStart) <= tolerance)
        m_drag = 1;
      else if (trimming && std::abs(value - shownEnd) <= tolerance)
        m_drag = 2;
      if (m_drag == 0) m_drag = 3;
      if (e.touch && m_drag == 3 && zoom > 1) {
        m_panOrigin = m_origin;
        m_panX = e.pos.x;
        m_drag = 4;
        m_manualView = true;
      }
      H()->capture(this);
      H()->setFocus(this);
      if (m_drag == 3 && seek) seek(std::clamp(value, start, end));
      return true;
    }
    if (e.type == PointerEvent::Move && m_drag == 4) {
      m_origin =
          std::clamp(m_panOrigin - (e.pos.x - m_panX) * m_dragSpan / std::max(1.0f, bounds().w),
                     0.0, std::max(0.0, duration - m_dragSpan));
      m_view.set(static_cast<float>(m_origin));
      H()->setCursor(IDC_SIZEWE);
      invalidate();
      return true;
    }
    if (e.type == PointerEvent::Move && (m_drag != 0)) {
      double const value =
          std::clamp(e.pos.x / std::max(1.0f, bounds().w), 0.0f, 1.0f) * m_dragSpan + m_origin;
      if (m_drag == 1)
        start = std::clamp(value, 0.0, std::max(0.0, end - .01));
      else if (m_drag == 2)
        end = std::clamp(value, std::min(duration, start + .01), duration);
      if (m_drag == 3) {
        if (seek) seek(std::clamp(value, start, end));
      } else if (changed)
        changed(start, end);
      invalidate();
      return true;
    }
    if (e.type == PointerEvent::Up && (m_drag != 0)) {
      if (e.touch && m_drag == 4 && std::abs(e.pos.x - m_panX) < 9 && seek)
        seek(std::clamp(m_panOrigin + e.pos.x / std::max(1.0f, bounds().w) * m_dragSpan, start,
                        end));
      m_drag = 0;
      H()->capture(nullptr);
      H()->setCursor(IDC_HAND);
      return true;
    }
    return false;
  }
  bool directTouch() const override { return true; }
  bool key(const KeyEvent& e) override {
    if (!enabled || (e.vk != VK_LEFT && e.vk != VK_RIGHT)) return false;
    if (seek) seek(std::clamp(position + (e.vk == VK_LEFT ? -1.0 : 1.0), start, end));
    return true;
  }
  void hover(bool on) override {
    if (on) H()->setCursor(IDC_HAND);
  }

 private:
  ComPtr<ID2D1PathGeometry> m_peakPath, m_bodyPath;
  double m_cacheOrigin = -1, m_cacheSpan = -1;
  float m_cacheWidth = -1, m_cacheBottom = -1;
  size_t m_cacheBins = 0;
  int m_drag = 0;
  double m_origin = 0, m_dragSpan = 1;
  bool m_initialized = false, m_manualView = false;
  double m_panOrigin = 0;
  float m_panX = 0;
  AnimatedFloat m_span{1}, m_view{0}, m_trim{0};
  AnimatedFloat m_wavePresence{1};
};
}  // namespace cr
