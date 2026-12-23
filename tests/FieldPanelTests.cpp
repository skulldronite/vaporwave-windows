// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "FieldTestSupport.h"
#include "MediaFixtures.h"
#include "core/App.h"
#include "core/TrackRecovery.h"
#include "json/json.hpp"
#include "library/TagReader.h"
#include "ui/AccentRoles.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/CardShuffle.h"
#include "ui/EmptyState.h"
#include "ui/FirstFound.h"
#include "ui/PanelDestination.h"
#include "ui/PlaybackFxButton.h"
#include "ui/QueueRowControls.h"
#include "ui/RowCache.h"
#include "ui/Scroll.h"
#include "ui/SelectableText.h"
#include "ui/SettingsInternal.h"
#include "ui/TextInput.h"
#include "ui/TrackActions.h"
#include "ui/TrackDetails.h"
#include "ui/TrackList.h"
#include "ui/Window.h"
#include "util/Apartment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>

namespace vw::tests::field {
using namespace cr;
using Session = UiSession;

void PopupDismissalAndFxStates() {
  Session session;
  int backdropReleases = 0;
  struct Backdrop : Widget {
    int* releases;
    explicit Backdrop(int& count) : releases(&count) {}
    bool pointer(const PointerEvent& event) override {
      if (event.type == PointerEvent::Up) ++*releases;
      return true;
    }
  };
  auto const backdrop = std::make_shared<Backdrop>(backdropReleases);
  session.window.setRoot(backdrop);
  backdrop->arrange({.w = 1000, .h = 800});
  Track track;
  Check(ReadTrackInfo(WriteWave("popup-dismiss.wav"), track), "popup fixture reads");
  ShowTrackDetails(track);
  auto* info = session.window.uiaPopups().back();
  Check(info->dismissOnBackdrop && !info->suspendWhenCovered,
        "information dismisses on backdrop and remains visible beneath child editors");
  Named(*info, L"Edit Track")->invoke();
  auto const* editor = session.window.uiaPopups().back();
  Check(!editor->dismissOnBackdrop, "editor does not dismiss on backdrop");
  Check(editor->bounds().w >= info->bounds().w && editor->bounds().h >= info->bounds().h,
        "child editor fully covers the retained information card");
  SendMessageW(session.window.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 1));
  Check(session.window.uiaPopups().size() == 2, "outside click cannot dismiss editor");
  session.window.closePopupsAfter(info);
  SendMessageW(session.window.hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 1));
  Check(session.window.uiaPopups().empty(), "outside click dismisses information");
  SendMessageW(session.window.hwnd(), WM_LBUTTONUP, 0, MAKELPARAM(1, 1));
  Check(backdropReleases == 0, "dismissal release cannot activate the underlying player");
  PlaybackFxButton fx([] {});
  fx.arrange({.w = 44, .h = 44});
  Animator::I().setFrameTime(NowMs() + 1000);
  auto const resting = Render(session, fx, 44, 44);
  Animator::I().setFrameTime(NowMs() + 2000);
  Check(resting == Render(session, fx, 44, 44), "paused FX icon has no decorative motion");
  ConfirmDeleteTrack(track);
  auto* confirmation = session.window.uiaPopups().back();
  auto const measured = confirmation->desired({.w = 1600, .h = 900});
  confirmation->arrange({.w = measured.w, .h = measured.h});
  auto const buttons = confirmation->children().back()->bounds();
  Check(buttons.y + buttons.h <= measured.h - 19.9f,
        "wrapped deletion dialog retains bottom button padding");
  Check((Named(*confirmation, L"Move to Recycle Bin") != nullptr) &&
            (Named(*confirmation, L"Cancel") != nullptr),
        "deletion requires explicit confirmation");
  Check(session.window.focus() == Named(*confirmation, L"Cancel"),
        "destructive dialog initially focuses Cancel");
  Named(*confirmation, L"Cancel")->invoke();
  Check(std::filesystem::exists(PathFromUtf8(track.path)), "cancel keeps the audio file");
  track.path = R"(\\server\music\generated-confirmation.wav)";
  ConfirmDeleteTrack(track);
  confirmation = session.window.uiaPopups().back();
  Check(confirmation->a11y.name == L"Permanently delete track?", "network title states permanence");
  Check((Named(*confirmation, L"Delete Permanently") != nullptr) &&
            (Named(*confirmation, L"Move to Recycle Bin") == nullptr),
        "network deletion requires explicitly permanent action");
  Check(Named(*confirmation,
              L"This file will not go to the Recycle Bin. It cannot be restored through Vaporwave "
              L"or the Windows Recycle Bin.") != nullptr,
        "network confirmation explains irreversibility");
  Check(session.window.focus() == Named(*confirmation, L"Cancel"), "network dialog focuses Cancel");
  Named(*confirmation, L"Cancel")->invoke();
  ShowTrackRecovery();
  Check(Named(*session.window.uiaPopups().back(),
              L"Restore recovery copies saved by earlier versions to their original location. New "
              L"network deletions are permanent. Existing files are never overwritten.") != nullptr,
        "existing recovery screen remains available with legacy wording");
}

void NumericAndDateInput() {
  Session session;
  auto const field = std::make_shared<TextInput>();
  field->inputKind = TextInput::InputKind::Number;
  session.window.setRoot(field);
  field->arrange({.w = 400, .h = 40});
  HWND edit = nullptr;
  EnumChildWindows(
      session.window.hwnd(),
      [](HWND child, LPARAM context) -> BOOL {
        wchar_t name[32]{};
        GetClassNameW(child, name, 32);
        if (std::wstring_view(name) == L"Edit") *reinterpret_cast<HWND*>(context) = child;
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&edit));
  Check(edit != nullptr, "native numeric input exists");
  SendMessageW(edit, WM_CHAR, 'A', 0);
  Check(field->text().empty(), "number field rejects letters before mutation");
  SendMessageW(edit, WM_CHAR, '2', 0);
  Check(field->text() == L"2", "number field accepts digits");
  SendMessageW(edit, EM_SETSEL, 0, -1);
  SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"A1"));
  Check(field->text() == L"2", "invalid replacement preserves existing text and selection");
  SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"12"));
  Check(field->text() == L"12", "valid selected replacement works");
  SendMessageW(edit, WM_UNDO, 0, 0);
  Check(field->text() == L"2", "filtered replacement retains native undo");
  field->inputKind = TextInput::InputKind::Date;
  field->setText(L"");
  for (wchar_t const c : std::wstring(L"20261217"))
    SendMessageW(edit, WM_CHAR, c, 0);
  Check(field->text() == L"2026-12-17", "date typing inserts separators");
  SendMessageW(edit, WM_CHAR, 'X', 0);
  Check(field->text() == L"2026-12-17", "date rejects letters without modifying value");
  SendMessageW(edit, EM_SETSEL, 0, -1);
  SendMessageW(edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"2026-12"));
  Check(field->text() == L"2026-12", "partial month precision is supported");
}
void PointerLyricsRetainScroll() {
  Session session;
  std::wstring text;
  for (int i = 0; i < 100; ++i)
    text += L"A long embedded lyric line\n";
  auto const lyric = std::make_shared<SelectableText>(text);
  auto const scroll = std::make_shared<ScrollView>();
  scroll->setContent(lyric);
  session.window.setRoot(scroll);
  scroll->arrange({.w = 350, .h = 220});
  scroll->scrollTo(300, false);
  lyric->pointer({.type = PointerEvent::Down, .pos = {.x = 50, .y = 320}, .button = 1});
  Near(scroll->offset(), 300, 0.01);
  lyric->pointer({.type = PointerEvent::Up, .pos = {.x = 50, .y = 340}, .button = 1});
  Near(scroll->offset(), 300, 0.01);
}
void ExactExtensionSearch() {
  Session session;
  std::vector<Track> tracks;
  for (auto const* ext : {"flac", "MP3", "aiff", "m4a", "opus", "wav", "ape", "oddformat"}) {
    Track track;
    track.title = "FLAC title";
    track.path = std::string("C:\\Synthetic\\song.") + ext;
    FinalizeTrack(track);
    tracks.push_back(std::move(track));
  }
  session.controller.snap = BuildSnapshot(std::move(tracks), 2);
  auto const page = MakeSearchPage();
  session.window.setRoot(page);
  auto const* list = dynamic_cast<TrackList*>(Named(*page, L"Search results"));
  Check(list != nullptr, "search list exists");
  for (auto const* query :
       {L".FLAC", L".mp3", L".aiff", L".m4a", L".opus", L".wav", L".ape", L".oddformat"}) {
    page->setFilter(query);
    Check(list->indices().size() == 1, "leading dot matches exactly one actual extension");
  }
  page->setFilter(L".fla");
  Check(list->indices().empty(), "extensions require an exact match");
  page->setFilter(L"FLAC");
  Check(list->indices().size() == 8, "ordinary text search still matches metadata");
}
void QueueHeaderMeasurements() {
  Session const session;
  PanelDestination destination([] {});
  float const smallWidth = destination.measure({.w = 500, .h = 34}).w;
  destination.setBack(true);
  Animator::I().setFrameTime(NowMs() + 100);
  float const between = destination.measure({.w = 500, .h = 34}).w;
  Animator::I().setFrameTime(NowMs() + 400);
  float const largeWidth = destination.measure({.w = 500, .h = 34}).w;
  Check(smallWidth < between && between < largeWidth, "lyrics destination width grows smoothly");
  TextStyle const style;
  now_playing_detail::QueueCountLabel count(style);
  count.setCount(1, false);
  Check(count.text() == L"1 song", "queue singular is correct");
  count.setCount(0, false);
  Check(count.text() == L"0 songs", "queue empty plural is correct");
}
void QueueHeaderReversesWithoutJump() {
  Session session;
  session.controller.lyrics.has = true;
  auto const view = std::make_shared<NowPlayingView>();
  session.window.setRoot(view);
  view->openPanel(0);
  view->arrange({.w = 1500, .h = 850});
  Animator::I().setFrameTime(NowMs() + 1000);
  Render(session, *view, 1500, 850);
  auto const findDestination = [&](auto&& self, Widget& root) -> PanelDestination* {
    if (auto* pill = dynamic_cast<PanelDestination*>(&root)) return pill;
    return cr::FirstFound(root.children(), [&](auto const& child) { return self(self, *child); });
  };
  auto* destination = findDestination(findDestination, *view);
  auto const* clear = Named(*view, L"Clear Upcoming");
  Check((destination != nullptr) && (clear != nullptr), "queue header actions exist");
  auto const* count = Named(*view, L"0 songs");
  Check(count != nullptr, "queue count exists");
  Near(count->bounds().y + count->bounds().h / 2,
       destination->bounds().y + destination->bounds().h / 2, 0.01);
  float const startX = destination->bounds().x;
  Animator::I().setFrameTime(NowMs());
  destination->invoke();
  Render(session, *view, 1500, 850);
  Near(destination->bounds().x, startX, 0.1);
  Check(clear->visible && !clear->a11y.enabled, "trash exits visually while disabled for lyrics");
  Sleep(110);
  Animator::I().setFrameTime(NowMs());
  Render(session, *view, 1500, 850);
  float const middleX = destination->bounds().x;
  Check(middleX > 16 && middleX < startX, "destination moves left through intermediate positions");
  destination->invoke();
  Render(session, *view, 1500, 850);
  Near(destination->bounds().x, middleX, 0.1);
  Check(clear->visible && clear->a11y.enabled,
        "rapid reversal restores trash without snapping visibility");
  Animator::I().setFrameTime(NowMs() + 1000);
  Render(session, *view, 1500, 850);
  Near(destination->bounds().x, startX, 0.1);
  auto const* lyricsToggle = Named(*view, L"Lyrics");
  // The lower icon remains the same toggle even when the header destination is Back to Queue.
  view->openPanel(1);
  Animator::I().setFrameTime(NowMs() + 1000);
  Render(session, *view, 1500, 850);
  Check(!clear->visible, "trash finishes leaving in lyrics");
  Check(Named(*view, L"Back to Queue") != nullptr && lyricsToggle != nullptr,
        "lyrics retains a clear return action");
}
void TrackEditorDraftAndSave() {
  Session session;
  session.window.setRoot(std::make_shared<Widget>());
  auto const path = WriteWave("ui-editor.wav");
  Track track;
  Check(ReadTrackInfo(path, track), "editor UI fixture reads");
  auto const original = ReadText(path);
  auto const input = [](auto&& self, Widget& root, std::wstring_view name) -> TextInput* {
    if (auto* field = dynamic_cast<TextInput*>(&root); field && field->a11y.name == name)
      return field;
    return cr::FirstFound(root.children(),
                          [&](auto const& child) { return self(self, *child, name); });
  };
  ShowTrackDetails(track);
  auto const open = [&] {
    auto popups = session.window.uiaPopups();
    Check(popups.size() == 1, "one details popup");
    auto* pencil = Named(*popups.front(), L"Edit Track");
    Check(pencil && pencil->a11y.enabled, "track details has an edit pencil");
    pencil->invoke();
  };
  auto const wait = [&](auto condition) {
    double const until = NowMs() + 5000;
    while (!condition() && NowMs() < until) {
      auto popups = session.window.uiaPopups();
      if (!popups.empty()) Render(session, *popups.back(), 800, 750);
      MSG message{};
      while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
      }
      Sleep(10);
    }
    Check(condition(), "asynchronous editor operation completes");
  };
  open();
  Check(session.window.uiaPopups().size() == 2, "information remains beneath editor");
  Check(!session.window.focusVisible(), "mouse-opened editor has no keyboard focus ring");
  auto* editor = session.window.uiaPopups().back();
  auto* title = input(input, *editor, L"Title");
  Check(title != nullptr, "editor contains title input");
  wait([&] { return title->a11y.enabled; });
  Check(title->text().empty(), "editor shows absent tags without the filename fallback");
  auto const* save = Named(*editor, L"Save Track");
  Check((save != nullptr) && !save->a11y.enabled, "unchanged draft cannot save");
  title->setText(L"UI edited title");
  title->onChange(title->text());
  Check(save->a11y.enabled, "changed valid draft can save");
  auto* date = input(input, *editor, L"Recording Date");
  date->setText(L"2026-02-30");
  date->onChange(date->text());
  Check(!save->a11y.enabled, "invalid date disables Save");
  date->setText(L"");
  date->onChange(date->text());
  Named(*editor, L"Close track editor")->invoke();
  Check(session.window.uiaPopups().size() == 3, "dirty cancel asks before discarding");
  Check(session.window.uiaPopups().back()->captureKey(KeyEvent{.vk = VK_ESCAPE}),
        "Escape is handled by discard prompt");
  Check(session.window.uiaPopups().size() == 2 && title->text() == L"UI edited title",
        "Escape keeps draft open and intact");
  Named(*editor, L"Close track editor")->invoke();
  Named(*session.window.uiaPopups().back(), L"Discard")->invoke();
  Check(ReadText(path) == original, "discard leaves the original byte-identical");
  open();
  editor = session.window.uiaPopups().back();
  title = input(input, *editor, L"Title");
  wait([&] { return title->a11y.enabled; });
  title->setText(L"UI edited title");
  title->onChange(title->text());
  Named(*editor, L"Save Track")->invoke();
  wait([&] { return session.window.uiaPopups().size() == 1; });
  Track updated;
  Check(ReadTrackInfo(path, updated) && updated.title == "UI edited title",
        "editor Save writes tags and returns to refreshed details");
  Check(session.window.uiaPopups().front()->a11y.name == L"UI edited title",
        "details title refreshed");
}

}  // namespace vw::tests::field
