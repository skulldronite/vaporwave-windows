// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/AutomationInternal.h"

namespace cr {

uia_detail::State::~State() {
  if (root != nullptr) root->Release();
}

uia_detail::State& uia_detail::CurrentState() {
  static State state;
  return state;
}

using namespace uia_detail;

// entry points
void UiaInit(UiaHost* host) {
  CurrentState().host = host;
}

LRESULT UiaHandleGetObject(HWND hwnd, WPARAM w, LPARAM l) {
  if ((CurrentState().host == nullptr) ||
      static_cast<LONG>(l) != static_cast<LONG>(UiaRootObjectId))
    return 0;
  if (CurrentState().root == nullptr) CurrentState().root = Elem::makeRoot();
  return UiaReturnRawElementProvider(hwnd, w, l,
                                     static_cast<IRawElementProviderSimple*>(CurrentState().root));
}

void UiaFocusChanged(Widget* w) {
  if ((CurrentState().host == nullptr) || (UiaClientsAreListening() == 0)) return;
  while ((w != nullptr) && w->a11y.role == Role::None)
    w = w->parent();
  if (w == nullptr) return;
  if (gsl::owner<Elem*> e = Elem::makeFor(w)) {
    UiaRaiseAutomationEvent(static_cast<IRawElementProviderSimple*>(e),
                            UIA_AutomationFocusChangedEventId);
    e->Release();
  }
}

void UiaStructureChanged() {
  if ((CurrentState().host == nullptr) || (CurrentState().root == nullptr) ||
      (UiaClientsAreListening() == 0))
    return;
  UiaRaiseStructureChangedEvent(static_cast<IRawElementProviderSimple*>(CurrentState().root),
                                StructureChangeType_ChildrenInvalidated, nullptr, 0);
}

void UiaShutdown() {
  if (CurrentState().root != nullptr) {
    UiaDisconnectProvider(static_cast<IRawElementProviderSimple*>(CurrentState().root));
    CurrentState().root->Release();
    CurrentState().root = nullptr;
  }
  UiaDisconnectAllProviders();
  CurrentState().host = nullptr;
}

}  // namespace cr
