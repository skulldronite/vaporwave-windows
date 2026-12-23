// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Intro.h"

#include "util/I18n.h"
#include "util/Log.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <numbers>
#include <utility>

namespace cr {
namespace {
float Ease(float x) {
  x = std::clamp(x, 0.0f, 1.0f);
  float lo = 0, hi = 1, t = x;
  for (int step = 0; step < 24; ++step) {
    t = (lo + hi) / 2;
    float const u = 1 - t;
    float const horizontal = 3 * u * u * t * 0.4f + 3 * u * t * t * 0.2f + t * t * t;
    if (horizontal < x)
      lo = t;
    else
      hi = t;
  }
  return 3 * (1 - t) * t * t + t * t * t;
}
float Brightness(float seconds) {
  // One shallow shimmer, with zero slope at both ends and no dark flashes.
  float const phase = std::clamp((seconds - 1.1f) / 0.225f, 0.0f, 1.0f);
  float const wave = std::sin(phase * std::numbers::pi_v<float>);
  return 1.0f - 0.08f * wave * wave;
}
ComPtr<ID2D1PathGeometry> Trace(const intro_detail::Lettering& word, float progress) {
  ComPtr<ID2D1PathGeometry> geometry;
  if (FAILED(H()->gfx().d2d()->CreatePathGeometry(&geometry))) return nullptr;
  ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(geometry->Open(&sink))) return nullptr;
  float remaining = word.total * progress;
  for (auto const& contour : word.contours) {
    if (remaining <= 0 || contour.empty()) break;
    sink->BeginFigure(D2D1::Point2F(contour[0].x, contour[0].y), D2D1_FIGURE_BEGIN_HOLLOW);
    for (size_t index = 1; index < contour.size() && remaining > 0; ++index) {
      Point const from = contour[index - 1], to = contour[index];
      float const length = std::hypot(to.x - from.x, to.y - from.y);
      float const part = length > 0 ? std::min(1.0f, remaining / length) : 1;
      sink->AddLine(
          D2D1::Point2F(from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part));
      remaining -= length;
    }
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
  }
  if (FAILED(sink->Close())) return nullptr;
  return geometry;
}
}  // namespace
Intro::Intro(std::shared_ptr<Widget> content) : m_content(std::move(content)) {
  a11y.role = Role::Window;
  a11y.name = L"Vaporwave";
  a11y.description = Tr(L"Intro animation. Click or press Escape to skip.");
  m_content->visible = false;
  add(m_content);
}
Size Intro::measure(Size avail) {
  m_content->measure(avail);
  return avail;
}
void Intro::arrange(Rect rect) {
  m_bounds = rect;
  m_content->arrange(Rect{.x = 0, .y = 0, .w = rect.w, .h = rect.h});
}
bool Intro::build() {
  try {
    return intro_detail::BuildLettering(m_word);
  } catch (std::bad_alloc const&) {
    vw::Log("intro: insufficient memory for lettering");
    return false;
  }
}
void Intro::finish() {
  if (m_finished) return;
  m_finished = true;
  m_content->visible = true;
  a11y.description.clear();
  invalidateLayout();
}
Widget* Intro::hitTest(Point point) {
  if (m_finished) return Widget::hitTest(point);
  return localBounds().contains(point) ? this : nullptr;
}
bool Intro::pointer(const PointerEvent& event) {
  if (m_finished) return false;
  if (event.type == PointerEvent::Up && event.button == 1) finish();
  return true;
}
bool Intro::key(const KeyEvent& event) {
  if (m_finished) return false;
  if (event.alt && event.vk == VK_F4) return false;
  if (event.vk == VK_ESCAPE || event.vk == VK_SPACE || event.vk == VK_RETURN) finish();
  return true;
}
void Intro::paint(Painter& painter) {
  if (m_finished) {
    m_letterCache = RowCache{};
    m_content->paint(painter);
    return;
  }
  if (!m_built) {
    m_built = true;
    if (!build()) {
      vw::Log("intro: lettering unavailable; showing library");
      finish();
      return;
    }
    m_start = FrameTimeMs();
  }
  auto const seconds = static_cast<float>((FrameTimeMs() - m_start) / 1000);
  if (seconds >= 1.875f) {
    finish();
    m_content->paint(painter);
    return;
  }
  float const fade = Ease((seconds - 1.525f) / 0.35f);
  // Prepare visible rows and their cached pictures before the reveal, while still covered.
  if (seconds >= 1.325f) m_content->paint(painter);
  painter.fillRect(localBounds(), WithAlpha(Pal().bg, 1 - fade));
  // Once the trace and shimmer settle, fading six wide geometry strokes each frame is
  // unnecessary GPU work. Reuse the finished lettering picture through the handoff.
  painter.pushOpacity(1 - fade, localBounds());
  m_letterCache.paint(painter, {.w = m_bounds.w, .h = m_bounds.h}, seconds >= 1.325f,
                      [this, seconds](const Painter& target) { paintLettering(target, seconds); });
  painter.popOpacity();
  invalidate();
}
void Intro::paintLettering(const Painter& painter, float seconds) {
  auto const geometry = Trace(m_word, Ease(seconds / 1.1f));
  if (geometry == nullptr) {
    finish();
    return;
  }
  Rect const bounds = m_word.bounds;
  float const scale = std::min(m_bounds.w * 0.5f / bounds.w, m_bounds.h * 0.4f / bounds.h);
  float const x = (m_bounds.w - bounds.w * scale) / 2 - bounds.x * scale;
  float const y = (m_bounds.h - bounds.h * scale) / 2 - bounds.y * scale;
  float const factor = std::clamp(bounds.w * scale / 295, 0.8f, 4.0f);
  float const glow = Brightness(seconds);
  ComPtr<ID2D1StrokeStyle> stroke;
  auto const properties = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                      D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
  H()->gfx().d2d()->CreateStrokeStyle(properties, nullptr, 0, &stroke);
  ComPtr<ID2D1GradientStopCollection> stops;
  D2D1_GRADIENT_STOP const colors[] = {D2D1::GradientStop(0, D2D1::ColorF(0xFF71CE)),
                                       D2D1::GradientStop(0.5f, D2D1::ColorF(0xD44BFF)),
                                       D2D1::GradientStop(1, D2D1::ColorF(0x01CDFE))};
  ComPtr<ID2D1LinearGradientBrush> gradient;
  ComPtr<ID2D1SolidColorBrush> solid;
  auto* const dc = painter.dc();
  if (Pal().dark && SUCCEEDED(dc->CreateGradientStopCollection(colors, 3, &stops)))
    dc->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(
            D2D1::Point2F(-x / scale, -y / scale),
            D2D1::Point2F((m_bounds.w - x) / scale, (m_bounds.h - y) / scale)),
        stops.Get(), &gradient);
  dc->CreateSolidColorBrush(D2D1::ColorF(0xFF1FA8), &solid);
  if (solid == nullptr) {
    finish();
    return;
  }
  D2D1_MATRIX_3X2_F previous;
  dc->GetTransform(&previous);
  dc->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) * D2D1::Matrix3x2F::Translation(x, y) *
                   previous);
  float const widths[] = {36, 26, 18, 11, 4, 1.4f};
  float const alphas[] = {0.05f, 0.09f, 0.16f, 0.26f, 1, 0.8f};
  for (size_t layer = 0; layer < std::size(widths); ++layer) {
    ID2D1Brush* brush =
        gradient != nullptr ? static_cast<ID2D1Brush*>(gradient.Get()) : solid.Get();
    if (layer == 5 || !Pal().dark) {
      unsigned int color = layer < 4 ? 0xFF9FE0 : 0xFF1FA8;
      if (layer == 5) color = 0xFFFFFF;
      solid->SetColor(D2D1::ColorF(color));
      brush = solid.Get();
    }
    brush->SetOpacity(alphas[layer] * glow);
    dc->DrawGeometry(geometry.Get(), brush, widths[layer] * factor / scale, stroke.Get());
  }
  dc->SetTransform(previous);
}
}  // namespace cr
