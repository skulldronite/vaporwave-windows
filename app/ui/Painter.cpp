// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/Widget.h"

#include <algorithm>
#include <iterator>

namespace cr {

// Painter
namespace {
D2D1_COLOR_F D(Color c) {
  return D2D1::ColorF(c.r, c.g, c.b, c.a);
}

}  // namespace

void Painter::clear(Color c) {
  m_dc->Clear(D(c));
}
void Painter::fillRect(Rect r, Color c) {
  brush(c);
  m_dc->FillRectangle(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), m_brush.Get());
}
void Painter::punch(Rect r) {
  D2D1_ANTIALIAS_MODE const old = m_dc->GetAntialiasMode();
  m_dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
  m_dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
  brush(Color{.r = 0, .g = 0, .b = 0, .a = 0});
  m_dc->FillRectangle(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), m_brush.Get());
  m_dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
  m_dc->SetAntialiasMode(old);
}
void Painter::fillRound(Rect r, float rad, Color c) {
  brush(c);
  m_dc->FillRoundedRectangle(
      D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), rad, rad), m_brush.Get());
}
void Painter::strokeRound(Rect r, float rad, float width, Color c, ID2D1StrokeStyle* style) {
  brush(c);
  float const h = width / 2;
  m_dc->DrawRoundedRectangle(
      D2D1::RoundedRect(D2D1::RectF(r.x + h, r.y + h, r.x + r.w - h, r.y + r.h - h), rad, rad),
      m_brush.Get(), width, style);
}
void Painter::gradient(Rect r, float radius, const std::vector<GradientStop>& stops, Point from,
                       Point to) {
  std::vector<D2D1_GRADIENT_STOP> gs;
  gs.reserve(stops.size());
  std::ranges::transform(stops, std::back_inserter(gs), [](const GradientStop& stop) {
    return D2D1::GradientStop(stop.position,
                              D2D1::ColorF(stop.color.r, stop.color.g, stop.color.b, stop.color.a));
  });
  ComPtr<ID2D1GradientStopCollection> coll;
  if (FAILED(m_dc->CreateGradientStopCollection(gs.data(), (UINT32)gs.size(), &coll))) return;
  ComPtr<ID2D1LinearGradientBrush> lb;
  if (FAILED(m_dc->CreateLinearGradientBrush(
          D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.x + from.x * r.w, r.y + from.y * r.h),
                                              D2D1::Point2F(r.x + to.x * r.w, r.y + to.y * r.h)),
          coll.Get(), &lb)))
    return;
  m_dc->FillRoundedRectangle(
      D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h), radius, radius), lb.Get());
}
void Painter::fillEllipse(Point centre, float rx, float ry, Color c) {
  brush(c);
  m_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(centre.x, centre.y), rx, ry), m_brush.Get());
}
void Painter::mirrorAcross(float width) {
  m_dc->SetTransform(D2D1::Matrix3x2F(-1, 0, 0, 1, width, 0));
  m_mirrored = true;
}
void Painter::beginUnmirrored(Rect box) {
  save();
  m_mirrorStack.push_back(m_mirrored);
  if (m_mirrored) scale(-1, 1, box.x + box.w / 2, 0);
  m_mirrored = false;
}
void Painter::endUnmirrored() {
  if (m_mirrorStack.empty()) return;
  m_mirrored = m_mirrorStack.back();
  m_mirrorStack.pop_back();
  restore();
}
void Painter::drawText(IDWriteTextLayout* l, Point at, Color c, bool followsWindow) {
  if (l == nullptr) return;
  brush(c);
  if (m_mirrored && !followsWindow) {
    // The glyphs are turned back about the text: a paragraph about its box, a line about the
    // text itself (its box can be much wider than it).
    DWRITE_TEXT_METRICS tm{};
    l->GetMetrics(&tm);
    float const centre =
        at.x + (tm.lineCount > 1 ? l->GetMaxWidth() / 2 : tm.left + tm.width / 2);
    D2D1_MATRIX_3X2_F old;
    m_dc->GetTransform(&old);
    m_dc->SetTransform(D2D1::Matrix3x2F::Scale(-1, 1, D2D1::Point2F(centre, 0)) * old);
    m_dc->DrawTextLayout(D2D1::Point2F(at.x, at.y), l, m_brush.Get(),
                         D2D1_DRAW_TEXT_OPTIONS_NO_SNAP);
    m_dc->SetTransform(old);
    return;
  }
  // Keep glyph baselines attached to fractional page/scroll transforms instead of hopping
  // independently to the next physical pixel during an animation.
  m_dc->DrawTextLayout(D2D1::Point2F(at.x, at.y), l, m_brush.Get(),
                       D2D1_DRAW_TEXT_OPTIONS_NO_SNAP);
}
void Painter::bitmap(ID2D1Bitmap* b, Rect dst, float opacity) {
  if (b == nullptr) return;
  if (m_mirrored) {  // a picture keeps its direction: only its place is mirrored
    D2D1_MATRIX_3X2_F old;
    m_dc->GetTransform(&old);
    m_dc->SetTransform(D2D1::Matrix3x2F::Scale(-1, 1, D2D1::Point2F(dst.x + dst.w / 2, 0)) * old);
    m_dc->DrawBitmap(b, D2D1::RectF(dst.x, dst.y, dst.x + dst.w, dst.y + dst.h), opacity,
                     D2D1_INTERPOLATION_MODE_LINEAR);
    m_dc->SetTransform(old);
    return;
  }
  m_dc->DrawBitmap(b, D2D1::RectF(dst.x, dst.y, dst.x + dst.w, dst.y + dst.h), opacity,
                   D2D1_INTERPOLATION_MODE_LINEAR);
}
void Painter::strokeCircle(Point centre, float radius, float width, ID2D1StrokeStyle* style,
                           Color c, float startDegrees) {
  brush(c);
  D2D1_MATRIX_3X2_F old;
  m_dc->GetTransform(&old);
  m_dc->SetTransform(D2D1::Matrix3x2F::Rotation(startDegrees, D2D1::Point2F(centre.x, centre.y)) *
                     old);
  m_dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(centre.x, centre.y), radius, radius), m_brush.Get(),
                    width, style);
  m_dc->SetTransform(old);
}
void Painter::strokeGeometry(ID2D1Geometry* g, ID2D1StrokeStyle* style, float geometryScale,
                             float tx, float ty, float width, Color c) {
  brush(c);
  D2D1_MATRIX_3X2_F old;
  m_dc->GetTransform(&old);
  m_dc->SetTransform(D2D1::Matrix3x2F::Scale(geometryScale, geometryScale) *
                     D2D1::Matrix3x2F::Translation(tx, ty) * old);
  m_dc->DrawGeometry(g, m_brush.Get(), width, style);
  m_dc->SetTransform(old);
}
void Painter::pushClip(Rect r) {
  m_dc->PushAxisAlignedClip(D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h),
                            D2D1_ANTIALIAS_MODE_ALIASED);
}
void Painter::popClip() {
  m_dc->PopAxisAlignedClip();
}
void Painter::save() {
  D2D1_MATRIX_3X2_F m;
  m_dc->GetTransform(&m);
  m_stack.push_back(m);
}
void Painter::restore() {
  if (!m_stack.empty()) {
    m_dc->SetTransform(m_stack.back());
    m_stack.pop_back();
  }
}
void Painter::pushOpacity(float a, Rect bounds) {
  m_dc->PushLayer(
      D2D1::LayerParameters1(
          D2D1::RectF(bounds.x, bounds.y, bounds.x + bounds.w, bounds.y + bounds.h), nullptr,
          D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), a),
      nullptr);
}
void Painter::popOpacity() {
  m_dc->PopLayer();
}
void Painter::rotate(float deg, float cx, float cy) {
  D2D1_MATRIX_3X2_F m;
  m_dc->GetTransform(&m);
  m_dc->SetTransform(D2D1::Matrix3x2F::Rotation(deg, D2D1::Point2F(cx, cy)) * m);
}
void Painter::scale(float sx, float sy, float cx, float cy) {
  D2D1_MATRIX_3X2_F m;
  m_dc->GetTransform(&m);
  m_dc->SetTransform(D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, cy)) * m);
}
void Painter::fillPolygon(const std::vector<Point>& pts, Color c) {
  if (pts.size() < 3) return;
  ComPtr<ID2D1Factory> f;
  m_dc->GetFactory(&f);
  ComPtr<ID2D1PathGeometry> g;
  if (FAILED(f->CreatePathGeometry(&g))) return;
  ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(g->Open(&sink))) return;
  sink->BeginFigure(D2D1::Point2F(pts[0].x, pts[0].y), D2D1_FIGURE_BEGIN_FILLED);
  for (size_t i = 1; i < pts.size(); ++i)
    sink->AddLine(D2D1::Point2F(pts[i].x, pts[i].y));
  sink->EndFigure(D2D1_FIGURE_END_CLOSED);
  sink->Close();
  brush(c);
  m_dc->FillGeometry(g.Get(), m_brush.Get());
}
void Painter::fillGeometry(ID2D1Geometry* g, Color c) {
  if (g == nullptr) return;
  brush(c);
  m_dc->FillGeometry(g, m_brush.Get());
}
void Painter::translate(float x, float y) {
  D2D1_MATRIX_3X2_F m;
  m_dc->GetTransform(&m);
  m_dc->SetTransform(D2D1::Matrix3x2F::Translation(x, y) * m);
}

}  // namespace cr
