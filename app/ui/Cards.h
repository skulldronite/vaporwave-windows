// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Reusable item widgets: a picture with rounded corners, an album / artist card (picture, title,
// subtitle), and a track row.
#include "ui/Controls.h"
#include "ui/RowCache.h"

namespace cr {

// a picture drawn with rounded corners, cover-fitted; shows a quiet placeholder until the picture
// is there
class ImageView : public Widget {
 public:
  explicit ImageView(float radius = 14) : radius(radius) { a11y.role = Role::Image; }
  void setBitmap(ComPtr<ID2D1Bitmap1> b);
  void paint(Painter& p) override;
  float radius;
  bool circle = false;
  const wchar_t* placeholder =
      nullptr;         // an icon-font glyph drawn on the quiet tile while there is no picture
  bool noArt = false;  // the item has no cover at all: draw the outlined note

 private:
  ComPtr<ID2D1Bitmap1> m_bmp;
  ComPtr<ID2D1BitmapBrush1> m_brush;
  uint32_t m_gen = 0;
};

// what to show for an item and how to get its picture
struct ItemData {
  std::wstring title, subtitle, extra, duration;
  uint64_t identity = 0;  // Stable track identity when a virtual row is rebound.
  std::string imageKey;   // cache key of the picture ("" = none)
  std::function<DecodedImage()> imageLoader;  // decodes the picture on a worker thread
};

class CoverCard : public Widget {
 public:
  explicit CoverCard(bool circle = false);
  void arrange(Rect r) override;
  void paint(Painter& p) override;
  void hover(bool on) override;
  void resetInteraction() override;
  bool pointer(const PointerEvent& e) override;
  bool key(const KeyEvent& e) override;
  void focusChanged(bool focused) override;
  void setData(const ItemData& d);
  void setPlayAction(std::function<void()> action);
  bool invokable() const override { return static_cast<bool>(onClick); }
  void invoke() override {
    if (onClick) onClick();
  }
  std::function<void()> onClick;
  std::function<void(Point windowDip)> onContext;  // right click

 private:
  class PlayButton;
  std::shared_ptr<PlayButton> m_play;
  std::shared_ptr<ImageView> m_img;
  std::shared_ptr<Label> m_title, m_sub;
  AnimatedFloat m_hover{0};
  bool m_down = false;
  std::string m_key;
  uint64_t m_token = 0;
};

class TrackRow : public Widget {
 public:
  TrackRow();
  void arrange(Rect r) override;
  void paint(Painter& p) override;
  void hover(bool on) override;
  void resetInteraction() override;
  bool pointer(const PointerEvent& e) override;
  void setData(const ItemData& d, bool fav);
  void setNumber(
      const std::wstring& number);  // album rows replace artwork with the file's track number
  void setHighlight(bool on) {
    m_highlight = on;
    m_cache.touch();
    invalidate();
  }
  bool albumColumn = true;
  void setCurrent(bool cur);  // the playing song: accent colour and a soft background
  // Favourites page: a heart on the right; ringStartMs > 0 while its removal is counting down
  // (kRingMs)
  void setHeart(bool show, bool filled, double ringStartMs);
  static constexpr double kRingMs = 5000;
  static constexpr double kRemovalMs = 300;
  void setRemovalStart(double start);
  Widget* hitTest(Point point) override;
  std::function<void()> onHeart;
  bool invokable() const override { return m_removalStart <= 0 && static_cast<bool>(onClick); }
  void invoke() override {
    if (invokable()) onClick();
  }
  std::function<void()> onClick;
  std::function<void(Point windowDip)> onContext;  // right click

 private:
  void paintLive(Painter& p);  // the row itself, drawn from scratch
  RowCache m_cache;            // a saved picture of the row while it sits still
  std::shared_ptr<ImageView> m_img;
  std::shared_ptr<Label> m_title, m_sub, m_album, m_dur, m_number;
  std::shared_ptr<IconButton> m_more;
  AnimatedFloat m_hover{0};
  bool m_down = false;
  bool m_highlight = false;
  bool m_fav = false, m_current = false, m_showHeart = false;
  AnimatedFloat m_currentAmount{0};
  Color m_titleInk{.r = -1};
  float m_paintedCurrent = -1;
  uint64_t m_identity = 0;
  bool m_currentReady = false;
  double m_ringStart = 0;
  double m_ringDrawStart = 0;
  AnimatedFloat m_ringPresence{0};
  double m_removalStart = 0;
  Rect heartRect() const { return Rect{.x = m_bounds.w - 88, .y = 12, .w = 32, .h = 32}; }
  std::string m_key;
  uint64_t m_token = 0;
};

}  // namespace cr
