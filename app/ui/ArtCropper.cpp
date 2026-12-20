// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <utility>
namespace cr::art_detail {
namespace fs = std::filesystem;
namespace {
fs::path ArtDir() {
  fs::path d = vw::AppDataDir() / L"playlist-art";
  std::error_code ec;
  fs::create_directories(d, ec);
  return d;
}

// ---- the cropper
class CropView : public Widget {
 public:
  static constexpr float kSize = 340;
  explicit CropView(DecodedImage img) : m_img(std::move(img)) {
    width = kSize;
    height = kSize;
    a11y.role = Role::Image;
    a11y.name = L"Picture to crop. Drag to move, scroll to zoom.";
    m_bmp = MakeBitmap(H()->gfx(), m_img);
  }
  bool ok() const { return m_bmp != nullptr; }
  Size measure(Size) override { return Size{.w = kSize, .h = kSize}; }
  void setZoom(float z) {
    float const zoom = std::clamp(z, 1.0f, 6.0f);
    float const ratio = zoom / m_zoom;
    m_ox *= ratio;
    m_oy *= ratio;
    m_zoom = zoom;
    clampOffset();
    invalidate();
  }
  void rotate(unsigned turns) {
    turns %= 4;
    for (unsigned turn = 0; turn < turns; ++turn) {
      DecodedImage rotated;
      rotated.width = m_img.height; rotated.height = m_img.width;
      rotated.bgra.resize(m_img.bgra.size());
      for (UINT y = 0; y < m_img.height; ++y)
        for (UINT x = 0; x < m_img.width; ++x) {
          size_t const from = (static_cast<size_t>(y) * m_img.width + x) * 4;
          size_t const to = (static_cast<size_t>(x) * rotated.width + m_img.height - 1 - y) * 4;
          std::copy_n(m_img.bgra.data() + from, 4, rotated.bgra.data() + to);
        }
      std::copy_n(m_img.accent, 3, rotated.accent);
      m_img = std::move(rotated);
      float const oldX = m_ox; m_ox = -m_oy; m_oy = oldX;
    }
    m_bmp = MakeBitmap(H()->gfx(), m_img); clampOffset(); invalidate();
  }
  std::function<void(float)> onZoom;

  void paint(Painter& p) override {
    Rect const r = localBounds();
    p.pushClip(r);
    p.fillRect(r, Pal().highest);
    if (m_bmp != nullptr) {
      float const s = scale();
      const float w = static_cast<float>(m_img.width) * s, h = static_cast<float>(m_img.height) * s;
      p.bitmap(m_bmp.Get(),
               Rect{.x = (kSize - w) / 2 + m_ox, .y = (kSize - h) / 2 + m_oy, .w = w, .h = h});
    }
    p.popClip();
    p.strokeRound(r, 0, 2, Pal().primary);
    // thirds
    for (int i = 1; i < 3; ++i) {
      p.fillRect(Rect{.x = kSize * static_cast<float>(i) / 3 - 0.5f, .y = 0, .w = 1, .h = kSize},
                 Color{.r = 1, .g = 1, .b = 1, .a = 0.25f});
      p.fillRect(Rect{.x = 0, .y = kSize * static_cast<float>(i) / 3 - 0.5f, .w = kSize, .h = 1},
                 Color{.r = 1, .g = 1, .b = 1, .a = 0.25f});
    }
  }
  bool pointer(const PointerEvent& e) override {
    if (e.type == PointerEvent::Down && e.button == 1) {
      m_drag = true;
      m_gx = e.pos.x;
      m_gy = e.pos.y;
      H()->capture(this);
      return true;
    }
    if (e.type == PointerEvent::Move && m_drag) {
      m_ox += e.pos.x - m_gx;
      m_oy += e.pos.y - m_gy;
      m_gx = e.pos.x;
      m_gy = e.pos.y;
      clampOffset();
      invalidate();
      return true;
    }
    if (e.type == PointerEvent::Up && m_drag) {
      m_drag = false;
      H()->capture(nullptr);
      return true;
    }
    if (e.type == PointerEvent::Wheel) {
      setZoom(m_zoom * (1 + 0.1f * e.wheel));
      if (onZoom) onZoom(m_zoom);
      return true;
    }
    return false;
  }
  void hover(bool on) override { H()->setCursor(on ? IDC_SIZEALL : IDC_ARROW); }

  // the visible square in source-pixel coordinates
  bool cropRect(float& sx, float& sy, float& side) const {
    float const s = scale();
    if (s <= 0) return false;
    side = kSize / s;
    sx = static_cast<float>(m_img.width) / 2.0f - (m_ox / s) - side / 2;
    sy = static_cast<float>(m_img.height) / 2.0f - (m_oy / s) - side / 2;
    sx = std::clamp(sx, 0.0f, std::max(0.0f, static_cast<float>(m_img.width) - side));
    sy = std::clamp(sy, 0.0f, std::max(0.0f, static_cast<float>(m_img.height) - side));
    return true;
  }
  const DecodedImage& image() const { return m_img; }

 private:
  float scale() const {
    return (m_img.width != 0u) && (m_img.height != 0u)
               ? std::max(kSize / static_cast<float>(m_img.width),
                          kSize / static_cast<float>(m_img.height)) *
                     m_zoom
               : 0.0f;
  }
  void clampOffset() {
    float const s = scale();
    const float mx = std::max(0.0f, (static_cast<float>(m_img.width) * s - kSize) / 2),
                my = std::max(0.0f, (static_cast<float>(m_img.height) * s - kSize) / 2);
    m_ox = std::clamp(m_ox, -mx, mx);
    m_oy = std::clamp(m_oy, -my, my);
  }
  DecodedImage m_img;
  ComPtr<ID2D1Bitmap1> m_bmp;
  float m_zoom = 1, m_ox = 0, m_oy = 0, m_gx = 0, m_gy = 0;
  bool m_drag = false;
};

}  // namespace

void ShowImageCropper(const std::wstring& file,
                     std::function<void(const DecodedImage&, float, float, float)> use,
                     std::function<void()> cancel) {
  DecodedImage img = DecodeImageFile(file.c_str(), 2048);
  if (!img.ok()) {
    H()->showToast(L"That picture could not be opened");
    return;
  }
  class CropCard : public ModalCard {
   public:
    explicit CropCard(std::function<void()> close) : ModalCard(L"Crop Artwork", 400.0f), cancel(std::move(close)) {}
    bool captureKey(const KeyEvent& e) override {
      if (e.vk != VK_ESCAPE) return false;
      cancel(); return true;
    }
    std::function<void()> cancel;
  };
  auto const card = std::make_shared<CropCard>(cancel);
  card->shareModalBackdrop = true;
  auto const view = std::make_shared<CropView>(std::move(img));
  if (!view->ok()) {
    H()->showToast(L"That picture could not be shown");
    return;
  }
  auto heading = card->children().front();
  card->remove(heading.get());
  auto header = std::make_shared<Stack>(false);
  header->cross = Align::Center; header->spacing = 4;
  heading->flex = 1; header->add(heading);
  for (unsigned turns : {1u, 2u}) {
    auto rotate = std::make_shared<IconButton>(L"\xE7AD", 15.0f, 30.0f,
        [view, turns] { view->rotate(turns); }, false, L"Segoe Fluent Icons");
    rotate->a11y.name = rotate->tooltip = turns == 1 ? L"Rotate 90 degrees" : L"Rotate 180 degrees";
    if (turns == 2) rotate->setBadge(L"2");
    header->add(rotate);
  }
  card->add(header);
  view->margin = Insets(0);
  auto const preview = std::make_shared<Stack>(true);
  preview->cross = Align::Center;
  preview->add(view);
  card->add(preview);
  auto const zoomRow = std::make_shared<Stack>(false);
  zoomRow->cross = Align::Center;
  zoomRow->spacing = 12;
  zoomRow->add(DimLabel(L"Zoom", 13, 600));
  auto const zoom = std::make_shared<Slider>();
  zoom->flex = 1;
  zoom->height = 24;
  zoom->alwaysShowThumb = true;
  zoom->a11y.name = L"Zoom";
  zoom->onChange = [v = view.get()](float val, bool) { v->setZoom(1 + 5 * val); };
  view->onZoom = [z = zoom.get()](float zm) { z->setValue((zm - 1) / 5); };
  zoomRow->add(zoom);
  card->add(zoomRow);
  card->add(DimLabel(L"Drag to move the picture, scroll or use the slider to zoom.", 12.5f, 400));
  std::weak_ptr<CropView> const wv = view;
  card->add(ButtonRow({std::make_shared<Button>(
                           L"Cancel", std::move(cancel), false),
                       std::make_shared<Button>(
                           L"Use Image",
                           [wv, use = std::move(use)] {
                             auto const v = wv.lock();
                             if (!v) return;
                             float sx = NAN, sy = NAN, side = NAN;
                             if (!v->cropRect(sx, sy, side)) return;
                             use(v->image(), sx, sy, side);
                           },
                           true)}));
  H()->showPopup(card, Point{.x = -1, .y = -1}, true);
}

void ShowCropper(uint64_t pid, const std::wstring& file) {
  if (Ctl().user.findPlaylist(pid) == nullptr) return;
  ShowImageCropper(file, [pid](const DecodedImage& image, float sx, float sy, float side) {
                             if (Ctl().user.findPlaylist(pid) == nullptr) { H()->closePopups(); return; }
                             fs::path const out =
                                 ArtDir() /
                                 (L"pl_" + std::to_wstring(pid) + L"_" +
                                  std::to_wstring(
                                      std::chrono::steady_clock::now().time_since_epoch().count() /
                                      1000) +
                                  L".png");
                             bool const ok = SaveSquarePng(image, sx, sy, side, out);
                             H()->closePopups();
                             if (!ok) {
                               H()->showToast(L"The picture could not be saved");
                               return;
                             }
                             Ctl().user.setPlaylistImage(pid, vw::PathToUtf8(out));
                             Ctl().notifyUserChanged();
                             H()->showToast(L"Playlist artwork updated");
                           }, [] { H()->closePopups(); });
}

}  // namespace cr::art_detail
