// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AutomationInternal.h"
#include "util/I18n.h"

#include <algorithm>
#include <cmath>

#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "oleaut32.lib")

namespace cr::uia_detail {

HRESULT STDMETHODCALLTYPE Elem::Navigate(NavigateDirection dir,
                                         gsl::owner<IRawElementProviderFragment*>* out) {
  *out = nullptr;
  Widget* w = widget();
  if (m_root) {
    auto kids = RootChildren();
    if (dir == NavigateDirection_FirstChild && !kids.empty())
      *out = make(kids.front());
    else if (dir == NavigateDirection_LastChild && !kids.empty())
      *out = make(kids.back());
    return S_OK;
  }
  if (w == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  if (dir == NavigateDirection_Parent) {
    Widget* p = ParentElement(w);
    if (p != nullptr)
      *out = make(p);
    else
      *out = makeRoot();
    return S_OK;
  }
  if (dir == NavigateDirection_FirstChild || dir == NavigateDirection_LastChild) {
    std::vector<Widget*> k;
    CollectChildren(w, k);
    if (!k.empty()) *out = make(dir == NavigateDirection_FirstChild ? k.front() : k.back());
    return S_OK;
  }
  auto sib = SiblingsOf(w);
  auto const it = std::ranges::find(sib, w);
  if (it == sib.end()) return S_OK;
  if (dir == NavigateDirection_NextSibling && it + 1 != sib.end()) *out = make(*(it + 1));
  if (dir == NavigateDirection_PreviousSibling && it != sib.begin()) *out = make(*(it - 1));
  return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::GetRuntimeId(SAFEARRAY** out) {
  if (out == nullptr) return E_POINTER;
  *out = nullptr;
  Widget const* w = widget();
  if (w == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  uint64_t const identity = m_root ? 1 : reinterpret_cast<uintptr_t>(w);
  int ids[3] = {UiaAppendRuntimeId, static_cast<int>(identity & 0x7FFFFFFFu),
                static_cast<int>(identity >> 31u)};
  SAFEARRAY* sa = SafeArrayCreateVector(VT_I4, 0, 3);
  if (sa == nullptr) return E_OUTOFMEMORY;
  for (LONG i = 0; i < 3; ++i)
    SafeArrayPutElement(sa, &i, &ids[i]);
  *out = sa;
  return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_BoundingRectangle(UiaRect* r) {
  *r = UiaRect{};
  if (CurrentState().host == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  HWND h = CurrentState().host->uiaHwnd();
  float const s = CurrentState().host->uiaScale();
  if (m_root) {
    RECT rc;
    GetWindowRect(h, &rc);
    *r = UiaRect{.left = static_cast<double>(rc.left),
                 .top = static_cast<double>(rc.top),
                 .width = static_cast<double>(rc.right - rc.left),
                 .height = static_cast<double>(rc.bottom - rc.top)};
    return S_OK;
  }
  Widget const* w = widget();
  if (w == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  Point const tl = w->toWindow(Point{.x = 0, .y = 0});
  POINT p{.x = static_cast<LONG>(std::lround(tl.x * s)),
          .y = static_cast<LONG>(std::lround(tl.y * s))};
  if (vw::CurrentLanguage().rtl) {  // the window is drawn mirrored
    RECT client{};
    GetClientRect(h, &client);
    p.x = client.right - static_cast<LONG>(std::lround((tl.x + w->bounds().w) * s));
  }
  ClientToScreen(h, &p);
  *r = UiaRect{.left = static_cast<double>(p.x),
               .top = static_cast<double>(p.y),
               .width = w->bounds().w * s,
               .height = w->bounds().h * s};
  return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::GetEmbeddedFragmentRoots(SAFEARRAY** out) {
  *out = nullptr;
  return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::SetFocus() {
  Widget* w = widget();
  if (w == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  if (!w->a11y.enabled) return UIA_E_ELEMENTNOTENABLED;
  if (w->focusable) H()->setFocus(w);
  return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_FragmentRoot(IRawElementProviderFragmentRoot** out) {
  *out = static_cast<IRawElementProviderFragmentRoot*>(makeRoot());
  return S_OK;
}

HRESULT STDMETHODCALLTYPE
Elem::ElementProviderFromPoint(double x, double y, gsl::owner<IRawElementProviderFragment*>* out) {
  *out = nullptr;
  if (CurrentState().host == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  if (!std::isfinite(x) || !std::isfinite(y) || x < LONG_MIN || x > LONG_MAX || y < LONG_MIN ||
      y > LONG_MAX)
    return E_INVALIDARG;
  POINT p{.x = static_cast<LONG>(std::lround(x)), .y = static_cast<LONG>(std::lround(y))};
  ScreenToClient(CurrentState().host->uiaHwnd(), &p);
  if (vw::CurrentLanguage().rtl) {
    RECT client{};
    GetClientRect(CurrentState().host->uiaHwnd(), &client);
    p.x = client.right - p.x;
  }
  float const s = CurrentState().host->uiaScale();
  Point const dip{.x = static_cast<float>(p.x) / s, .y = static_cast<float>(p.y) / s};
  Widget* hit = nullptr;
  auto pops = CurrentState().host->uiaPopups();
  for (size_t i = pops.size(); i-- > 0 && (hit == nullptr);) {
    Rect const b = pops[i]->bounds();
    if (b.contains(dip)) hit = pops[i]->hitTest(Point{.x = dip.x - b.x, .y = dip.y - b.y});
  }
  if ((hit == nullptr) && (CurrentState().host->uiaRoot() != nullptr))
    hit = CurrentState().host->uiaRoot()->hitTest(dip);
  while ((hit != nullptr) && hit->a11y.role == Role::None)
    hit = hit->parent();
  if ((hit != nullptr) && hit != CurrentState().host->uiaRoot()) *out = make(hit);
  return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::GetFocus(gsl::owner<IRawElementProviderFragment*>* out) {
  *out = nullptr;
  if (CurrentState().host == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
  Widget* f = CurrentState().host->uiaFocus();
  while ((f != nullptr) && f->a11y.role == Role::None)
    f = f->parent();
  if (f != nullptr) *out = make(f);
  return S_OK;
}

}  // namespace cr::uia_detail
