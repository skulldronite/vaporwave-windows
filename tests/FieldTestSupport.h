// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// The field tests, spread over several files.
#include "UiTestSupport.h"

namespace vw::tests::field {

void RecycleGeneratedFixture();
void LegacyNetworkRecovery();
void PopupDismissalAndFxStates();
void ArtworkRotationMatchesPixels();
void NumericAndDateInput();
void PointerLyricsRetainScroll();
void QueueHeaderMeasurements();
void QueueHeaderReversesWithoutJump();
void ExactExtensionSearch();
void TrackEditorDraftAndSave();
void PastedColourAndSliderDefaults();
void TextScrollsWithField();
void SearchOutlineFollowsFocus();
void DeckFollowsTheme();
void TextGlyphsStayStable();
void ControlBackspaceDeletesWord();
void SearchGlyphEntryAndRemoval();
void FractionalTextMotion();
void SearchFilteringTracksIdentity();
void SearchSortScrollsSmoothly();

}  // namespace vw::tests::field
