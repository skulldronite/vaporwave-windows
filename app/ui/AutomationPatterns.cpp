#include "ui/AutomationInternal.h"

#include <algorithm>
#include <cmath>

#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "oleaut32.lib")

namespace cr::uia_detail {

HRESULT STDMETHODCALLTYPE Elem::Invoke() {
    Widget* w = widget();
    if (w == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!w->a11y.enabled) return UIA_E_ELEMENTNOTENABLED;
    w->invoke();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::Toggle() {
    auto* sw = dynamic_cast<Switch*>(widget());
    if (sw == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!sw->a11y.enabled) return UIA_E_ELEMENTNOTENABLED;
    sw->set(!sw->isOn());
    if (sw->onChange) sw->onChange(sw->isOn());
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_ToggleState(ToggleState* s) {
    auto const* sw = dynamic_cast<Switch*>(widget());
    if (sw == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    *s = sw->isOn() ? ToggleState_On : ToggleState_Off;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::SetValue(double v) {
    if (!std::isfinite(v) || v < 0 || v > 1) return E_INVALIDARG;
    auto* sl = dynamic_cast<Slider*>(widget());
    if (sl == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    if (!sl->a11y.enabled) return UIA_E_ELEMENTNOTENABLED;
    sl->setValue(static_cast<float>(v));
    if (sl->onChange) sl->onChange(sl->value(), true);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_Value(double* v) {
    auto const* sl = dynamic_cast<Slider*>(widget());
    if (sl == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    *v = sl->value();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_IsReadOnly(BOOL* b) {
    *b = FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_Maximum(double* v) {
    *v = 1.0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_Minimum(double* v) {
    *v = 0.0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_LargeChange(double* v) {
    *v = 0.1;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_SmallChange(double* v) {
    auto const* sl = dynamic_cast<Slider*>(widget());
    *v = (sl != nullptr) ? sl->step : 0.05;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::SetValue(LPCWSTR s) {
    auto* t = dynamic_cast<TextInput*>(widget());
    if (t == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    if (s == nullptr) return E_INVALIDARG;
    if (!t->a11y.enabled) return UIA_E_ELEMENTNOTENABLED;
    t->setText(s);
    if (t->onChange) t->onChange(s);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_Value(BSTR* s) {
    auto const* t = dynamic_cast<TextInput*>(widget());
    if (t == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    *s = SysAllocString(t->text().c_str());
    return S_OK;
}

Widget* Elem::widget() const {
    if (CurrentState().host == nullptr) return nullptr;
    auto const s = m_w.lock();
    auto const* host = CurrentState().host;
    auto const popups = host->uiaPopups();
    for (Widget* ancestor = s.get(); ancestor != nullptr; ancestor = ancestor->parent()) {
        if (!ancestor->visible || !ancestor->a11y.exposed) return nullptr;
        if (ancestor == host->uiaRoot() || std::ranges::find(popups, ancestor) != popups.end()) return s.get();
    }
    return nullptr;
}

gsl::owner<IRawElementProviderFragment*> Elem::make(Widget* w) {
    return makeFor(w);
}

gsl::owner<Elem*> Elem::makeFor(Widget* w) {
    std::weak_ptr<Widget> wk;
    try {
        wk = w->shared_from_this();
    } catch (...) {
        return nullptr;
    }
    return new Elem(wk, false);
}
gsl::owner<Elem*> Elem::makeRoot() {
    return new Elem((CurrentState().host != nullptr) && (CurrentState().host->uiaRoot() != nullptr)
                        ? CurrentState().host->uiaRoot()->weak_from_this()
                        : std::weak_ptr<Widget>(),
                    true);
}

}  // namespace cr::uia_detail
