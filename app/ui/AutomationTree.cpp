#include "ui/AutomationInternal.h"

#include <algorithm>
#include <cmath>

#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "oleaut32.lib")

namespace cr::uia_detail {

// ------------------------------------------------------------------------------------------------ tree helpers
// the widgets that appear in the automation tree: those with a role; containers without one are looked through
void CollectChildren(Widget const* w, std::vector<Widget*>& out) {
    if (w == nullptr || !w->visible || !w->a11y.exposed) return;
    for (const auto& k : w->children()) {
        if (!k->visible || !k->a11y.exposed) continue;
        if (k->a11y.role != Role::None)
            out.push_back(k.get());
        else
            CollectChildren(k.get(), out);
    }
}
std::vector<Widget*> RootChildren() {
    std::vector<Widget*> out;
    if (CurrentState().host == nullptr) return out;
    if (const Widget* r = CurrentState().host->uiaRoot()) CollectChildren(r, out);
    for (Widget* p : CurrentState().host->uiaPopups()) {
        if (p->a11y.role != Role::None)
            out.push_back(p);
        else
            CollectChildren(p, out);
    }
    return out;
}
Widget* ParentElement(Widget const* w) {  // nullptr: the window itself
    for (Widget* p = w->parent(); p != nullptr; p = p->parent()) {
        if (p == CurrentState().host->uiaRoot()) return nullptr;
        if (p->a11y.role != Role::None) return p;
    }
    return nullptr;
}
std::vector<Widget*> SiblingsOf(const Widget* w) {
    const Widget* p = ParentElement(w);
    std::vector<Widget*> v;
    if (p != nullptr)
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
}  // namespace cr::uia_detail
