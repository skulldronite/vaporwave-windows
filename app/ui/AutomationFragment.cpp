#include "ui/AutomationInternal.h"

#include <algorithm>
#include <cmath>

#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "oleaut32.lib")

namespace cr::uia_detail {

HRESULT STDMETHODCALLTYPE Elem::Navigate(NavigateDirection dir, gsl::owner<IRawElementProviderFragment*>* out) {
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
    Widget const* w = widget();
    int ids[2] = {UiaAppendRuntimeId,
                  m_root ? 1 : static_cast<int>(reinterpret_cast<uintptr_t>(w) & uintptr_t{0x7FFFFFFF})};
    SAFEARRAY* sa = SafeArrayCreateVector(VT_I4, 0, 2);
    if (sa == nullptr) return E_OUTOFMEMORY;
    for (LONG i = 0; i < 2; ++i)
        SafeArrayPutElement(sa, &i, &ids[i]);
    *out = sa;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_BoundingRectangle(UiaRect* r) {
    *r = UiaRect{};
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
    POINT p{.x = static_cast<LONG>(std::lround(tl.x * s)), .y = static_cast<LONG>(std::lround(tl.y * s))};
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
    if (w->focusable) H()->setFocus(w);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_FragmentRoot(IRawElementProviderFragmentRoot** out) {
    *out = static_cast<IRawElementProviderFragmentRoot*>(makeRoot());
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::ElementProviderFromPoint(double x, double y,
                                                         gsl::owner<IRawElementProviderFragment*>* out) {
    *out = nullptr;
    POINT p{.x = static_cast<LONG>(std::lround(x)), .y = static_cast<LONG>(std::lround(y))};
    ScreenToClient(CurrentState().host->uiaHwnd(), &p);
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
    Widget* f = CurrentState().host->uiaFocus();
    while ((f != nullptr) && f->a11y.role == Role::None)
        f = f->parent();
    if (f != nullptr) *out = make(f);
    return S_OK;
}

}  // namespace cr::uia_detail
