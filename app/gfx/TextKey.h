// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// What identifies a cached text layout: the text, the style and the size it is wrapped at. Every
// label asks for its layout on every frame, so looking one up must not build a string or allocate:
// the lookup uses a TextKeyView that only points at the caller's text, and a TextKey (which owns
// its strings) is made only when a new layout is stored. Numbers are rounded as before (size to
// 0.01, width to 0.1, ...), so requests that look the same share one layout.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace cr {

struct TextKeyView {
  std::wstring_view text, family;
  std::int32_t size = 0, lineHeight = 0, tracking = 0, maxWidth = 0, maxHeight = 0, weight = 0;
  std::uint32_t maxLines = 0;
  std::uint8_t align = 0;
  bool trim = false;
};

struct TextKey {
  std::wstring text, family;
  TextKeyView numbers;  // the numeric fields; its two views are not used (see view())
  [[nodiscard]] TextKeyView view() const {
    TextKeyView v = numbers;
    v.text = text;
    v.family = family;
    return v;
  }
  static TextKey Own(const TextKeyView& v) {
    return TextKey{.text = std::wstring(v.text), .family = std::wstring(v.family), .numbers = v};
  }
};

inline const TextKeyView& ViewOf(const TextKeyView& v) {
  return v;
}
inline TextKeyView ViewOf(const TextKey& k) {
  return k.view();
}

struct TextKeyHash {
  using is_transparent = void;
  template <class K>
  std::size_t operator()(const K& key) const {
    TextKeyView const v = ViewOf(key);
    std::size_t h = std::hash<std::wstring_view>{}(v.text);
    auto const mix = [&h](std::uint64_t x) {
      h ^= static_cast<std::size_t>(x) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    };
    mix(std::hash<std::wstring_view>{}(v.family));
    mix(static_cast<std::uint32_t>(v.size));
    mix(static_cast<std::uint32_t>(v.lineHeight));
    mix(static_cast<std::uint32_t>(v.tracking));
    mix(static_cast<std::uint32_t>(v.maxWidth));
    mix(static_cast<std::uint32_t>(v.maxHeight));
    mix(static_cast<std::uint32_t>(v.weight));
    mix((std::uint64_t{v.maxLines} << 16) | (std::uint64_t{v.align} << 8) | (v.trim ? 1u : 0u));
    return h;
  }
};

struct TextKeyEqual {
  using is_transparent = void;
  template <class A, class B>
  bool operator()(const A& a, const B& b) const {
    TextKeyView const x = ViewOf(a), y = ViewOf(b);
    return x.size == y.size && x.lineHeight == y.lineHeight && x.tracking == y.tracking &&
           x.maxWidth == y.maxWidth && x.maxHeight == y.maxHeight && x.weight == y.weight &&
           x.maxLines == y.maxLines && x.align == y.align && x.trim == y.trim &&
           x.text == y.text && x.family == y.family;
  }
};

}  // namespace cr
