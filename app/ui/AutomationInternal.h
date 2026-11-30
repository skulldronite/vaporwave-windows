#pragma once

#include "ui/Automation.h"
#include "ui/Controls.h"
#include "ui/TextInput.h"
#include "util/Owner.h"

#include <uiautomation.h>
#include <uiautomationcoreapi.h>

#include <atomic>

namespace cr::uia_detail {

class Elem;
struct State {
    State() = default;
    ~State();
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    State(State&&) = delete;
    State& operator=(State&&) = delete;
    UiaHost* host = nullptr;
    gsl::owner<Elem*> root = nullptr;
};
State& CurrentState();
void CollectChildren(Widget const* w, std::vector<Widget*>& out);
std::vector<Widget*> RootChildren();
Widget* ParentElement(Widget const* w);
std::vector<Widget*> SiblingsOf(const Widget* w);
int ControlType(Role r);
VARIANT Bstr(const std::wstring& s);
VARIANT Int(int i);
VARIANT Bool(bool b);

class Elem final : public IRawElementProviderSimple,
                   public IRawElementProviderFragment,
                   public IRawElementProviderFragmentRoot,
                   public IInvokeProvider,
                   public IToggleProvider,
                   public IRangeValueProvider,
                   public IValueProvider {
public:
    Elem(std::weak_ptr<Widget> w, bool root) : m_w(std::move(w)), m_root(root) {}

    // ---- IUnknown
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;

    // ---- IRawElementProviderSimple
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* o) override;
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID id, IUnknown** out) override;
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT* v) override;
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** p) override;

    // ---- IRawElementProviderFragment
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection dir, gsl::owner<IRawElementProviderFragment*>* out) override;
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** out) override;
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* r) override;
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** out) override;
    HRESULT STDMETHODCALLTYPE SetFocus() override;
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** out) override;

    // ---- IRawElementProviderFragmentRoot
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y,
                                                       gsl::owner<IRawElementProviderFragment*>* out) override;
    HRESULT STDMETHODCALLTYPE GetFocus(gsl::owner<IRawElementProviderFragment*>* out) override;

    // ---- patterns
    HRESULT STDMETHODCALLTYPE Invoke() override;
    HRESULT STDMETHODCALLTYPE Toggle() override;
    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState* s) override;
    HRESULT STDMETHODCALLTYPE SetValue(double v) override;
    HRESULT STDMETHODCALLTYPE get_Value(double* v) override;
    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* b) override;
    HRESULT STDMETHODCALLTYPE get_Maximum(double* v) override;
    HRESULT STDMETHODCALLTYPE get_Minimum(double* v) override;
    HRESULT STDMETHODCALLTYPE get_LargeChange(double* v) override;
    HRESULT STDMETHODCALLTYPE get_SmallChange(double* v) override;
    // IValueProvider (text fields): the value is the text
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR s) override;
    HRESULT STDMETHODCALLTYPE get_Value(BSTR* s) override;

    static gsl::owner<Elem*> makeFor(Widget* w);
    static gsl::owner<Elem*> makeRoot();

    Elem(const Elem&) = delete;
    Elem& operator=(const Elem&) = delete;
    Elem(Elem&&) = delete;
    Elem& operator=(Elem&&) = delete;

protected:
    // COM providers are destroyed by Release(), never by their clients.
    ~Elem() = default;

private:
    Widget* widget() const;
    static gsl::owner<IRawElementProviderFragment*> make(Widget* w);
    std::weak_ptr<Widget> m_w;
    bool m_root;
    std::atomic<ULONG> m_ref{1};
};

}  // namespace cr::uia_detail
