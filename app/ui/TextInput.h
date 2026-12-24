// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include <cstdint>
// A text field. Typing, selection, copy / paste, undo, right-click menu and input methods
// (Japanese, Chinese, emoji panel...) all come from the native Windows edit control, which sits
// inside the field; the rest of the app only sees this widget (text, placeholder, change / submit
// events), so the native control can be replaced by a custom one later without touching any screen.
//
// A child window with an empty region supplies native input, caret geometry, selection and IME.
// Its text is painted into the main frame in every state, so font metrics and scrolling stay
// consistent.
#include "ui/Widget.h"

#include <functional>

namespace cr {

class TextInput : public Widget {
 public:
  explicit TextInput(std::wstring placeholder = L"");
  ~TextInput() override;
  TextInput(const TextInput&) = delete;
  TextInput& operator=(const TextInput&) = delete;
  TextInput(TextInput&&) = delete;
  TextInput& operator=(TextInput&&) = delete;

  void setText(const std::wstring& t);
  void setEnabled(bool enabled);
  std::wstring text() const;
  void caretToEnd();
  float trailingInset = 0;
  std::function<void()> onActivate;  // deliberate pointer click, including the native edit
  void focusField();                 // puts the caret in the field
  bool character(wchar_t value) override;
  bool key(const KeyEvent& event) override;
  std::function<void(const std::wstring&)> onChange;  // every edit
  std::function<void(const std::wstring&)> onSubmit;  // Enter
  std::function<void()> onEscape;
  enum class InputKind : uint8_t { Text, Number, Date };
  InputKind inputKind = InputKind::Text;
  bool centered = false;
  bool searchIcon = true;  // the magnifier on the left (the search box); off for plain name fields
  bool searchStyle = false;  // compact title-bar field with a traced focus outline
  bool controllerKeyboard = true;
  bool keepCaret = false;  // show the caret while another control holds focus
  // Controller A: replaces the on-screen keyboard (a time field opens its own number editor).
  std::function<void(std::shared_ptr<Widget> parentPopup)> padActivate;
  std::weak_ptr<Widget> focusPeer;  // suggestions belong to the same editing session

  Size measure(Size avail) override;
  void arrange(Rect r) override;
  void paint(Painter& p) override;
  bool pointer(const PointerEvent& e) override;
  void hover(bool on) override;
  void focusChanged(bool f) override;

  void place(bool afterPresent = false);
  LRESULT controlColors(HDC dc);
  void notification(WORD code);

 private:
  void ensureEdit();
  bool shown() const;
  void paintChrome(Painter& p);
  void paintInk(Painter& p);
  static int nativeCaretX();
  int measuredCaretX(DWORD at) const;
  HWND m_host = nullptr, m_edit = nullptr;
  HFONT m_font = nullptr;
  HBRUSH m_brush = nullptr;
  uint32_t m_brushRgb = 0xFFFFFFFF;
  std::wstring m_placeholder;
  AnimatedFloat m_focusA{0}, m_hover{0};
  bool m_focused = false, m_changing = false;
  double m_lastClick = 0;
  Point m_clickAt;
  float m_fontScale = 0;
  Rect m_inkBox;
  // Only presentation is animated; the native EDIT always owns the latest text and selection.
  ComPtr<ID2D1Bitmap1> m_lastInk, m_oldInk;
  std::wstring m_paintedText;
  AnimatedFloat m_inkTransition{1};
  float m_changeX = 0, m_changeEnd = 0;
  bool m_deleting = false, m_oldBlank = false;
  UINT m_inkWidth = 0, m_inkHeight = 0;
  uint32_t m_inkGeneration = 0;
  bool m_composing = false;
  double m_caretActivity = 0;
  friend LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
  friend LRESULT CALLBACK EditHostProc(HWND, UINT, WPARAM, LPARAM);
};

}  // namespace cr
