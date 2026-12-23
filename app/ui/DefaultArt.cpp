// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/DefaultArt.h"

#include "core/App.h"

#include <algorithm>

namespace cr {
namespace {

// The note, drawn in a 1 x 1 square. A path belongs to the Direct2D factory, not to the
// graphics device, so it survives device recovery. A new factory requires new geometry.
ID2D1PathGeometry* NoteShape() {
  static ComPtr<ID2D1PathGeometry> note;
  static ComPtr<ID2D1Factory1> factory;
  if (H() == nullptr) return nullptr;
  if (factory.Get() != H()->gfx().d2d()) {
    note.Reset();
    factory = H()->gfx().d2d();
  }
  if (note != nullptr) return note.Get();
  ComPtr<ID2D1PathGeometry> geometry;
  ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(H()->gfx().d2d()->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink)))
    return nullptr;
  auto const at = [](float x, float y) { return D2D1::Point2F(x, y); };
  auto const curve = [&](D2D1_POINT_2F a, D2D1_POINT_2F b, D2D1_POINT_2F c) {
    sink->AddBezier(D2D1::BezierSegment(a, b, c));
  };
  sink->SetFillMode(D2D1_FILL_MODE_WINDING);
  sink->BeginFigure(at(0.474f, 0.285f), D2D1_FIGURE_BEGIN_FILLED);
  curve(at(0.474f, 0.230f), at(0.500f, 0.205f), at(0.545f, 0.205f));  // the stem's rounded top
  curve(at(0.600f, 0.205f), at(0.650f, 0.268f), at(0.715f, 0.290f));  // the flag, upper edge
  curve(at(0.760f, 0.305f), at(0.790f, 0.290f), at(0.790f, 0.325f));  // its tip
  curve(at(0.790f, 0.370f), at(0.745f, 0.395f), at(0.690f, 0.400f));  // lower edge, back
  curve(at(0.640f, 0.405f), at(0.600f, 0.390f), at(0.555f, 0.372f));  // to the stem
  sink->AddLine(at(0.555f, 0.640f));
  curve(at(0.555f, 0.730f), at(0.500f, 0.805f), at(0.400f, 0.805f));  // the head, bottom
  curve(at(0.300f, 0.805f), at(0.243f, 0.745f), at(0.250f, 0.675f));  // left side
  curve(at(0.258f, 0.600f), at(0.330f, 0.552f), at(0.405f, 0.552f));  // top
  curve(at(0.440f, 0.552f), at(0.474f, 0.556f), at(0.474f, 0.560f));  // to the stem
  sink->EndFigure(D2D1_FIGURE_END_CLOSED);
  if (FAILED(sink->Close())) return nullptr;
  note = std::move(geometry);
  return note.Get();
}

ID2D1StrokeStyle* RoundStroke() {
  static ComPtr<ID2D1StrokeStyle> style;
  static ComPtr<ID2D1Factory1> factory;
  if (H() == nullptr) return nullptr;
  if (factory.Get() != H()->gfx().d2d()) {
    style.Reset();
    factory = H()->gfx().d2d();
  }
  if (style == nullptr)
    H()->gfx().d2d()->CreateStrokeStyle(
        D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                    D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
        nullptr, 0, &style);
  return style.Get();
}

D2D1_COLOR_F Of(Color c) {
  return D2D1::ColorF(c.r, c.g, c.b, c.a);
}

Color ArtAccent() {
  return Pal().primary;
}

}  // namespace

bool NoArtAccent(float rgb[3]) {
  Color const accent = ArtAccent();
  rgb[0] = accent.r;
  rgb[1] = accent.g;
  rgb[2] = accent.b;
  return true;
}

// The tile follows the theme: a dark tinted tile with a bright note in the dark
// theme, a pale tinted tile with a softer note in the light one.
void DrawNoArt(Painter& p, Rect r, float radius) {
  DrawNoArt(p, r, radius, ArtAccent());
}

void DrawNoArt(Painter& p, Rect r, float radius, Color accent) {
  if (r.w <= 0 || r.h <= 0) return;
  ID2D1PathGeometry* note = NoteShape();
  Palette const& pal = Pal();
  float h = 0, s = 0, v = 0;
  ToHsv(accent, h, s, v);
  Color const white{.r = 1, .g = 1, .b = 1, .a = 1};
  Color const tile = pal.dark ? FromHsv(h, 0.55f, 0.07f) : FromHsv(h, 0.10f, 0.96f);
  p.fillRound(r, radius, tile);
  if (note == nullptr) return;
  float const size = std::min(r.w, r.h);
  float const x = r.x + (r.w - size) / 2, y = r.y + (r.h - size) / 2;
  // the body: bright in the middle of the head, the theme's colour towards the edge
  Color const centre = Mix(accent, white, pal.dark ? 0.82f : 0.55f);
  Color const middle = Mix(accent, white, pal.dark ? 0.35f : 0.18f);
  Color const edge = pal.dark ? accent : FromHsv(h, s, v * 0.92f);
  D2D1_GRADIENT_STOP const stops[] = {{.position = 0.0f, .color = Of(centre)},
                                      {.position = 0.55f, .color = Of(middle)},
                                      {.position = 1.0f, .color = Of(edge)}};
  ComPtr<ID2D1GradientStopCollection> collection;
  ComPtr<ID2D1RadialGradientBrush> brush;
  ID2D1DeviceContext* dc = p.dc();
  if (FAILED(dc->CreateGradientStopCollection(stops, 3, &collection)) ||
      FAILED(dc->CreateRadialGradientBrush(
          D2D1::RadialGradientBrushProperties(D2D1::Point2F(0.40f, 0.66f), D2D1::Point2F(0, 0),
                                              0.50f, 0.50f),
          collection.Get(), &brush)))
    return;
  D2D1_MATRIX_3X2_F old;
  dc->GetTransform(&old);
  dc->SetTransform(D2D1::Matrix3x2F::Scale(size, size) * D2D1::Matrix3x2F::Translation(x, y) * old);
  dc->FillGeometry(note, brush.Get());
  dc->SetTransform(old);
  p.strokeGeometry(note, RoundStroke(), size, x, y, 0.010f, WithAlpha(accent, 0.9f));
}

}  // namespace cr
