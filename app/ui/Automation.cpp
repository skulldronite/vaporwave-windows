#include "ui/Automation.h"

#include "ui/Controls.h"
#include "ui/TextInput.h"

#include <uiautomation.h>
#include <uiautomationcoreapi.h>

#include <algorithm>
#include <atomic>

#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "oleaut32.lib")

namespace cr {

namespace {

UiaHost* g_host = nullptr;

// ------------------------------------------------------------------------------------------------ tree helpers
// the widgets that appear in the automation tree: those with a role; containers without one are looked through
void CollectChildren(Widget* w, std::vector<Widget*>& out) {
    for (auto& k : w->children()) {
        if (!k->visible) continue;
        if (k->a11y.role != Role::None)
            out.push_back(k.get());
        else
            CollectChildren(k.get(), out);
    }
}
std::vector<Widget*> RootChildren() {
    std::vector<Widget*> out;
    if (!g_host) return out;
    if (Widget* r = g_host->uiaRoot()) CollectChildren(r, out);
    for (Widget* p : g_host->uiaPopups()) {
        if (p->a11y.role != Role::None)
            out.push_back(p);
        else
            CollectChildren(p, out);
    }
    return out;
}
Widget* ParentElement(Widget* w) {  // nullptr: the window itself
    for (Widget* p = w->parent(); p; p = p->parent()) {
        if (p == g_host->uiaRoot()) return nullptr;
        if (p->a11y.role != Role::None) return p;
    }
    return nullptr;
}
std::vector<Widget*> SiblingsOf(Widget* w) {
    Widget* p = ParentElement(w);
    std::vector<Widget*> v;
    if (p)
        CollectChildren(p, v);
    else
        v = RootChildren();
    return v;
}

int ControlType(Role r) {
    switch (r) {
    case Role::Window:
        return UIA_WindowControlTypeId;
    case Role::Pane:
        return UIA_PaneControlTypeId;
    case Role::Text:
        return UIA_TextControlTypeId;
    case Role::Button:
        return UIA_ButtonControlTypeId;
    case Role::Image:
        return UIA_ImageControlTypeId;
    case Role::List:
        return UIA_ListControlTypeId;
    case Role::ListItem:
        return UIA_ListItemControlTypeId;
    case Role::Slider:
        return UIA_SliderControlTypeId;
    case Role::Edit:
        return UIA_EditControlTypeId;
    case Role::Menu:
        return UIA_MenuControlTypeId;
    case Role::MenuItem:
        return UIA_MenuItemControlTypeId;
    case Role::Tab:
        return UIA_TabControlTypeId;
    case Role::TabItem:
        return UIA_TabItemControlTypeId;
    case Role::CheckBox:
        return UIA_CheckBoxControlTypeId;
    case Role::ScrollBar:
        return UIA_ScrollBarControlTypeId;
    case Role::ToolTip:
        return UIA_ToolTipControlTypeId;
    default:
        return UIA_PaneControlTypeId;
    }
}

VARIANT Bstr(const std::wstring& s) {
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_BSTR;
    v.bstrVal = SysAllocString(s.c_str());
    return v;
}
VARIANT Int(int i) {
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = i;
    return v;
}
VARIANT Bool(bool b) {
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_BOOL;
    v.boolVal = b ? VARIANT_TRUE : VARIANT_FALSE;
    return v;
}

// ------------------------------------------------------------------------------------------------ the provider object
class Elem : public IRawElementProviderSimple,
             public IRawElementProviderFragment,
             public IRawElementProviderFragmentRoot,
             public IInvokeProvider,
             public IToggleProvider,
             public IRangeValueProvider,
             public IValueProvider {
public:
    Elem(std::weak_ptr<Widget> w, bool root) : m_w(std::move(w)), m_root(root) {}

    // ---- IUnknown
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_ref; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --m_ref;
        if (!r) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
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

    // ---- IRawElementProviderSimple
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* o) override {
        *o = (ProviderOptions)(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID id, IUnknown** out) override {
        *out = nullptr;
        Widget* w = widget();
        if (!w && !m_root) return UIA_E_ELEMENTNOTAVAILABLE;
        if (m_root || !w) return S_OK;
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
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT* v) override {
        VariantInit(v);
        Widget* w = widget();
        if (m_root) {
            if (id == UIA_NamePropertyId)
                *v = Bstr(w ? w->a11y.name : L"Vaporwave");
            else if (id == UIA_ControlTypePropertyId)
                *v = Int(UIA_WindowControlTypeId);
            else if (id == UIA_FrameworkIdPropertyId)
                *v = Bstr(L"Vaporwave");
            return S_OK;
        }
        if (!w) return UIA_E_ELEMENTNOTAVAILABLE;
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
            *v = Bool(g_host->uiaFocus() == w);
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
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** p) override {
        *p = nullptr;
        if (m_root) return UiaHostProviderFromHwnd(g_host->uiaHwnd(), p);
        return S_OK;
    }

    // ---- IRawElementProviderFragment
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection dir, IRawElementProviderFragment** out) override {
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
        if (!w) return UIA_E_ELEMENTNOTAVAILABLE;
        if (dir == NavigateDirection_Parent) {
            Widget* p = ParentElement(w);
            *out = p ? make(p) : makeRoot();
            return S_OK;
        }
        if (dir == NavigateDirection_FirstChild || dir == NavigateDirection_LastChild) {
            std::vector<Widget*> k;
            CollectChildren(w, k);
            if (!k.empty()) *out = make(dir == NavigateDirection_FirstChild ? k.front() : k.back());
            return S_OK;
        }
        auto sib = SiblingsOf(w);
        auto it = std::find(sib.begin(), sib.end(), w);
        if (it == sib.end()) return S_OK;
        if (dir == NavigateDirection_NextSibling && it + 1 != sib.end()) *out = make(*(it + 1));
        if (dir == NavigateDirection_PreviousSibling && it != sib.begin()) *out = make(*(it - 1));
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** out) override {
        Widget* w = widget();
        int ids[2] = {UiaAppendRuntimeId, m_root ? 1 : (int)(reinterpret_cast<uintptr_t>(w) & 0x7FFFFFFF)};
        SAFEARRAY* sa = SafeArrayCreateVector(VT_I4, 0, 2);
        if (!sa) return E_OUTOFMEMORY;
        for (LONG i = 0; i < 2; ++i)
            SafeArrayPutElement(sa, &i, &ids[i]);
        *out = sa;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* r) override {
        *r = UiaRect{};
        HWND h = g_host->uiaHwnd();
        float s = g_host->uiaScale();
        if (m_root) {
            RECT rc;
            GetWindowRect(h, &rc);
            *r = UiaRect{(double)rc.left, (double)rc.top, (double)(rc.right - rc.left), (double)(rc.bottom - rc.top)};
            return S_OK;
        }
        Widget* w = widget();
        if (!w) return UIA_E_ELEMENTNOTAVAILABLE;
        Point tl = w->toWindow(Point{0, 0});
        POINT p{(LONG)std::lround(tl.x * s), (LONG)std::lround(tl.y * s)};
        ClientToScreen(h, &p);
        *r = UiaRect{(double)p.x, (double)p.y, w->bounds().w * s, w->bounds().h * s};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** out) override {
        *out = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFocus() override {
        Widget* w = widget();
        if (!w) return UIA_E_ELEMENTNOTAVAILABLE;
        if (w->focusable) H()->setFocus(w);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** out) override {
        *out = static_cast<IRawElementProviderFragmentRoot*>(makeRoot());
        return S_OK;
    }

    // ---- IRawElementProviderFragmentRoot
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** out) override {
        *out = nullptr;
        POINT p{(LONG)std::lround(x), (LONG)std::lround(y)};
        ScreenToClient(g_host->uiaHwnd(), &p);
        float s = g_host->uiaScale();
        Point dip{p.x / s, p.y / s};
        Widget* hit = nullptr;
        auto pops = g_host->uiaPopups();
        for (size_t i = pops.size(); i-- > 0 && !hit;) {
            Rect b = pops[i]->bounds();
            if (b.contains(dip)) hit = pops[i]->hitTest(Point{dip.x - b.x, dip.y - b.y});
        }
        if (!hit && g_host->uiaRoot()) hit = g_host->uiaRoot()->hitTest(dip);
        while (hit && hit->a11y.role == Role::None)
            hit = hit->parent();
        if (hit && hit != g_host->uiaRoot()) *out = make(hit);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** out) override {
        *out = nullptr;
        Widget* f = g_host->uiaFocus();
        while (f && f->a11y.role == Role::None)
            f = f->parent();
        if (f) *out = make(f);
        return S_OK;
    }

    // ---- patterns
    HRESULT STDMETHODCALLTYPE Invoke() override {
        Widget* w = widget();
        if (!w) return UIA_E_ELEMENTNOTAVAILABLE;
        if (!w->a11y.enabled) return UIA_E_ELEMENTNOTENABLED;
        w->invoke();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Toggle() override {
        auto* sw = dynamic_cast<Switch*>(widget());
        if (!sw) return UIA_E_ELEMENTNOTAVAILABLE;
        sw->set(!sw->isOn());
        if (sw->onChange) sw->onChange(sw->isOn());
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState* s) override {
        auto* sw = dynamic_cast<Switch*>(widget());
        if (!sw) return UIA_E_ELEMENTNOTAVAILABLE;
        *s = sw->isOn() ? ToggleState_On : ToggleState_Off;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetValue(double v) override {
        auto* sl = dynamic_cast<Slider*>(widget());
        if (!sl) return UIA_E_ELEMENTNOTAVAILABLE;
        sl->setValue((float)v);
        if (sl->onChange) sl->onChange(sl->value(), true);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Value(double* v) override {
        auto* sl = dynamic_cast<Slider*>(widget());
        if (!sl) return UIA_E_ELEMENTNOTAVAILABLE;
        *v = sl->value();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* b) override {
        *b = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Maximum(double* v) override {
        *v = 1.0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Minimum(double* v) override {
        *v = 0.0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_LargeChange(double* v) override {
        *v = 0.1;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_SmallChange(double* v) override {
        auto* sl = dynamic_cast<Slider*>(widget());
        *v = sl ? sl->step : 0.05;
        return S_OK;
    }
    // IValueProvider (text fields): the value is the text
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR s) override {
        auto* t = dynamic_cast<TextInput*>(widget());
        if (!t) return UIA_E_ELEMENTNOTAVAILABLE;
        t->setText(s);
        if (t->onChange) t->onChange(s);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Value(BSTR* s) override {
        auto* t = dynamic_cast<TextInput*>(widget());
        if (!t) return UIA_E_ELEMENTNOTAVAILABLE;
        *s = SysAllocString(t->text().c_str());
        return S_OK;
    }

    static Elem* makeFor(Widget* w);
    static Elem* makeRoot();

private:
    Widget* widget() const {
        auto s = m_w.lock();
        return s.get();
    }
    IRawElementProviderFragment* make(Widget* w) {
        Elem* e = makeFor(w);
        return e;
    }
    std::weak_ptr<Widget> m_w;
    bool m_root;
    std::atomic<ULONG> m_ref{1};
};

Elem* Elem::makeFor(Widget* w) {
    std::weak_ptr<Widget> wk;
    try {
        wk = w->shared_from_this();
    } catch (...) {
        return nullptr;
    }
    return new Elem(wk, false);
}
Elem* Elem::makeRoot() {
    return new Elem(g_host && g_host->uiaRoot() ? g_host->uiaRoot()->weak_from_this() : std::weak_ptr<Widget>(), true);
}

Elem* g_root = nullptr;

}  // namespace

// ------------------------------------------------------------------------------------------------ entry points
void UiaInit(UiaHost* host) {
    g_host = host;
}

LRESULT UiaHandleGetObject(HWND hwnd, WPARAM w, LPARAM l) {
    if (!g_host || (LONG)l != (LONG)UiaRootObjectId) return 0;
    if (!g_root) g_root = Elem::makeRoot();
    return UiaReturnRawElementProvider(hwnd, w, l, static_cast<IRawElementProviderSimple*>(g_root));
}

void UiaFocusChanged(Widget* w) {
    if (!g_host || !UiaClientsAreListening()) return;
    while (w && w->a11y.role == Role::None)
        w = w->parent();
    if (!w) return;
    if (Elem* e = Elem::makeFor(w)) {
        UiaRaiseAutomationEvent(static_cast<IRawElementProviderSimple*>(e), UIA_AutomationFocusChangedEventId);
        e->Release();
    }
}

void UiaStructureChanged() {
    if (!g_host || !g_root || !UiaClientsAreListening()) return;
    UiaRaiseStructureChangedEvent(static_cast<IRawElementProviderSimple*>(g_root),
                                  StructureChangeType_ChildrenInvalidated, nullptr, 0);
}

void UiaShutdown() {
    if (g_root) {
        UiaDisconnectProvider(static_cast<IRawElementProviderSimple*>(g_root));
        g_root->Release();
        g_root = nullptr;
    }
    UiaDisconnectAllProviders();
    g_host = nullptr;
}

}  // namespace cr
