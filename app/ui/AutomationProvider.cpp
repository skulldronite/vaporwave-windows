#include "ui/AutomationInternal.h"

#include <algorithm>
#include <cmath>

#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "oleaut32.lib")

namespace cr::uia_detail {

ULONG STDMETHODCALLTYPE Elem::AddRef() {
    return ++m_ref;
}

ULONG STDMETHODCALLTYPE Elem::Release() {
    ULONG const r = --m_ref;
    if (r == 0u) delete this;
    return r;
}

HRESULT STDMETHODCALLTYPE Elem::QueryInterface(REFIID id, void** out) {
    *out = nullptr;
    if (id == __uuidof(IUnknown) || id == __uuidof(IRawElementProviderSimple))
        *out = static_cast<IRawElementProviderSimple*>(this);
    else if (id == __uuidof(IRawElementProviderFragment))
        *out = static_cast<IRawElementProviderFragment*>(this);
    else if (id == __uuidof(IRawElementProviderFragmentRoot) && m_root)
        *out = static_cast<IRawElementProviderFragmentRoot*>(this);
    else if (id == __uuidof(IInvokeProvider))
        *out = static_cast<IInvokeProvider*>(this);
    else if (id == __uuidof(IToggleProvider))
        *out = static_cast<IToggleProvider*>(this);
    else if (id == __uuidof(IRangeValueProvider))
        *out = static_cast<IRangeValueProvider*>(this);
    else if (id == __uuidof(IValueProvider))
        *out = static_cast<IValueProvider*>(this);
    else
        return E_NOINTERFACE;
    AddRef();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_ProviderOptions(ProviderOptions* o) {
    *o = (ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::GetPatternProvider(PATTERNID id, IUnknown** out) {
    *out = nullptr;
    Widget* w = widget();
    if ((w == nullptr) && !m_root) return UIA_E_ELEMENTNOTAVAILABLE;
    if (m_root || (w == nullptr)) return S_OK;
    bool ok = false;
    if (id == UIA_InvokePatternId)
        ok = w->a11y.role == Role::Button || w->invokable();
    else if (id == UIA_TogglePatternId)
        ok = dynamic_cast<Switch*>(w) != nullptr;
    else if (id == UIA_RangeValuePatternId)
        ok = dynamic_cast<Slider*>(w) != nullptr;
    else if (id == UIA_ValuePatternId)
        ok = dynamic_cast<TextInput*>(w) != nullptr;
    if (ok) {
        *out = static_cast<IRawElementProviderSimple*>(this);
        AddRef();
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::GetPropertyValue(PROPERTYID id, VARIANT* v) {
    VariantInit(v);
    Widget const* w = widget();
    if (m_root) {
        if (id == UIA_NamePropertyId)
            *v = Bstr((w != nullptr) ? w->a11y.name : L"Vaporwave");
        else if (id == UIA_ControlTypePropertyId)
            *v = Int(UIA_WindowControlTypeId);
        else if (id == UIA_FrameworkIdPropertyId)
            *v = Bstr(L"Vaporwave");
        return S_OK;
    }
    if (w == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    switch (id) {
    case UIA_NamePropertyId:
        *v = Bstr(w->a11y.name);
        break;
    case UIA_ControlTypePropertyId:
        *v = Int(ControlType(w->a11y.role));
        break;
    case UIA_IsEnabledPropertyId:
        *v = Bool(w->a11y.enabled);
        break;
    case UIA_IsKeyboardFocusablePropertyId:
        *v = Bool(w->focusable);
        break;
    case UIA_HasKeyboardFocusPropertyId:
        *v = Bool(CurrentState().host->uiaFocus() == w);
        break;
    case UIA_IsControlElementPropertyId:
    case UIA_IsContentElementPropertyId:
        *v = Bool(true);
        break;
    case UIA_IsOffscreenPropertyId:
        *v = Bool(!w->visible);
        break;
    case UIA_FrameworkIdPropertyId:
        *v = Bstr(L"Vaporwave");
        break;
    case UIA_ClassNamePropertyId:
        *v = Bstr(L"VaporwaveWidget");
        break;
    case UIA_HelpTextPropertyId:
        if (!w->tooltip.empty()) *v = Bstr(w->tooltip);
        break;
    case UIA_FullDescriptionPropertyId:
        if (!w->a11y.description.empty()) *v = Bstr(w->a11y.description);
        break;
    default:
        break;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE Elem::get_HostRawElementProvider(IRawElementProviderSimple** p) {
    *p = nullptr;
    if (CurrentState().host == nullptr) return UIA_E_ELEMENTNOTAVAILABLE;
    if (m_root) return UiaHostProviderFromHwnd(CurrentState().host->uiaHwnd(), p);
    return S_OK;
}

}  // namespace cr::uia_detail
