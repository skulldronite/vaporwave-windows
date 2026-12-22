// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/TrackEditor.h"
#include "ui/TrackDetails.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/Scroll.h"
#include "ui/TextInput.h"
#include "core/App.h"
#include "core/Pickers.h"
#include "library/TrackEditor.h"
#include "library/TagReader.h"
#include "util/Text.h"
#include "util/I18n.h"

#include <chrono>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <future>

namespace cr {
namespace {
static const wchar_t* const names[] = {TrNoop(L"Title"),          TrNoop(L"Artist"),
                                         TrNoop(L"Album"),          TrNoop(L"Album Artist"),
                                         TrNoop(L"Genre"),          TrNoop(L"Recording Date"),
                                         TrNoop(L"Track Number"),   TrNoop(L"Disc Number")};
class EditorBody : public Widget {
 public:
  std::shared_ptr<Stack> art = std::make_shared<Stack>(true);
  std::shared_ptr<Stack> fields = std::make_shared<Stack>(true);
  EditorBody() {
    art->cross = fields->cross = Align::Stretch;
    art->spacing = 10; fields->spacing = 12;
    add(art); add(fields);
  }
  Size measure(Size avail) override {
    bool const wide = avail.w >= 570;
    auto const a = art->desired({.w = 180, .h = 1e6f});
    auto const f = fields->desired({.w = wide ? avail.w - 216 : avail.w - 8, .h = 1e6f});
    return {.w = avail.w, .h = wide ? std::max(a.h, f.h) : a.h + 20 + f.h};
  }
  void arrange(Rect r) override {
    m_bounds = r; bool const wide = r.w >= 570;
    auto const a = art->desired({.w = 180, .h = 1e6f});
    art->arrange({.x = wide ? 0.0f : (r.w - 180) / 2, .y = 0, .w = 180, .h = a.h});
    fields->arrange({.x = wide ? 208.0f : 0.0f, .y = wide ? 0.0f : a.h + 20,
                     .w = wide ? r.w - 216 : r.w - 8, .h = wide ? r.h : r.h - a.h - 20});
  }
};

class EditorSaveButton : public IconButton {
 public:
  explicit EditorSaveButton(std::function<void()> action)
      : IconButton(L"\xE74E", 16, 32, std::move(action), false, L"Segoe Fluent Icons") {}
  void setSaving(bool saving) { m_saving = saving; invalidate(); }
 protected:
  void paintGlyph(Painter& painter, Rect rect, Color ink) override {
    if (!m_saving) { IconButton::paintGlyph(painter, rect, ink); return; }
    float const phase = static_cast<float>(std::fmod(FrameTimeMs(), 900.0) / 900.0);
    for (int i = 0; i < 8; ++i) {
      float const angle = (phase + static_cast<float>(i) / 8) * 6.2831853f;
      painter.fillRound({.x = rect.w / 2 + std::cos(angle) * 7 - 1.2f,
                         .y = rect.h / 2 + std::sin(angle) * 7 - 1.2f,
                         .w = 2.4f, .h = 2.4f}, 1.2f,
                        WithAlpha(Pal().text, 0.2f + static_cast<float>(i) * 0.1f));
    }
    invalidate();
  }
 private:
  bool m_saving = false;
};
class TrackEditor : public Widget {
 public:
  explicit TrackEditor(vw::Track track, Widget* parent,
                       std::function<void(const vw::Track&)> saved)
      : m_track(std::move(track)), m_parentDialog(parent), m_saved(std::move(saved)) {
    shareModalBackdrop = true;
    a11y.role = Role::Pane; a11y.name = Tr(L"Track Editor");
    m_title = DimLabel(Tr(L"Edit Track"), 20, 700); add(m_title);
    m_close = std::make_shared<IconButton>(
        L"\xE711", 14.0f, 32.0f, [this] { close(); }, false, L"Segoe Fluent Icons");
    m_close->a11y.name = m_close->tooltip = Tr(L"Close track editor"); add(m_close);
    m_body = std::make_shared<EditorBody>();
    m_scroll = std::make_shared<ScrollView>(); m_scroll->setContent(m_body); add(m_scroll);
    m_cover = std::make_shared<ImageView>(14.0f); m_cover->width = m_cover->height = 180;
    m_cover->noArt = true; m_body->art->add(m_cover);
    auto bytes = vw::ReadCoverBytes(m_track);
    if (!bytes.empty())
      m_cover->setBitmap(
          MakeBitmap(H()->gfx(), DecodeImageMemory(bytes.data(), bytes.size(), 180)));
    m_art = std::make_shared<Button>(Tr(L"Change Artwork"), [this] { pickArtwork(); }, false);
    m_body->art->add(m_art);
    auto technical = DimLabel(vw::Widen(vw::TechnicalDetails(m_track)), 12, 400);
    technical->style.trim = false; m_body->art->add(technical);
    m_body->art->add(DimLabel(Tr(L"Encoding is read-only."), 12, 400));
    m_status = DimLabel(Tr(L"Reading file metadata..."), 12.5f, 400);
    m_status->style.trim = false; m_body->art->add(m_status);
    bool const wav =
        vw::EqualsNoCase(vw::PathToUtf8(vw::PathFromUtf8(m_track.path).extension()), ".wav");
    for (size_t i = 0; i < vw::kEditFieldCount; ++i) {
      if (wav && (i == 3 || i == 7)) continue;
      auto pair = std::make_shared<Stack>(true); pair->cross = Align::Stretch; pair->spacing = 4;
      pair->add(DimLabel(i == 5 ? Tr(L"Recording Date (YYYY-MM-DD)") : Tr(names[i]), 12.5f, 600));
      auto input = std::make_shared<TextInput>(
          i == 5 ? Tr(L"YYYY-MM-DD (year or year-month also accepted)") : L"");
      if (i == 5) input->inputKind = TextInput::InputKind::Date;
      if (i >= 6) input->inputKind = TextInput::InputKind::Number;
      input->searchIcon = false; input->height = 38; input->a11y.name = Tr(names[i]);
      input->onChange = [this](const std::wstring&) { update(); };
      input->onEscape = [this] { close(); };
      input->onSubmit = [this](const std::wstring&) { save(); };
      input->onActivate = [this, weak = std::weak_ptr<TextInput>(input)] {
        if (auto field = weak.lock()) {
          float top = field->toWindow({}).y - m_scroll->toWindow({}).y;
          if (top < 0) m_scroll->scrollTo(m_scroll->offset() + top - 20, true);
          else if (top + 50 > m_scroll->bounds().h)
            m_scroll->scrollTo(m_scroll->offset() + top + 50 - m_scroll->bounds().h, true);
        }
      };
      m_inputs[i] = input; pair->add(input); m_body->fields->add(pair);
    }
    if (wav) {
      auto note =
          DimLabel(Tr(L"WAV: artwork, album artist and disc editing are unavailable."), 12, 400);
      note->style.trim = false; m_body->art->add(note);
    }
    m_save = std::make_shared<EditorSaveButton>([this] { save(); });
    m_save->a11y.name = m_save->tooltip = Tr(L"Save Track"); add(m_save);
    enable(false);
    auto path = vw::PathFromUtf8(m_track.path);
    m_read = std::async(std::launch::async, [path] { return vw::ReadEditableTrack(path); });
  }
  Size measure(Size avail) override {
    return {.w = std::min(760.0f, avail.w - 32), .h = std::min(650.0f, avail.h - 32)};
  }
  void arrange(Rect r) override {
    m_bounds = r;
    m_title->arrange({.x = 24, .y = 20, .w = r.w - 136, .h = 28});
    m_close->arrange({.x = r.w - 48, .y = 16, .w = 32, .h = 32});
    m_save->arrange({.x = r.w - 84, .y = 16, .w = 32, .h = 32});
    m_scroll->arrange({.x = 24, .y = 62, .w = r.w - 48, .h = std::max(1.0f, r.h - 86)});
  }
  bool captureKey(const KeyEvent& e) override {
    if (e.vk == VK_ESCAPE) { close(); return true; }
    return m_busy && e.vk != VK_TAB;
  }
  bool pointer(const PointerEvent& e) override {
    if (e.type == PointerEvent::Down && e.button == 1) H()->setFocus(nullptr);
    return e.type == PointerEvent::Down || e.type == PointerEvent::Up;
  }
  void popupClosed() override { m_closed = true; }
  void paint(Painter& p) override {
    p.fillRound(localBounds(), 22, Pal().container);
    p.strokeRound(localBounds(), 22, 1, WithAlpha(Pal().outlineVar, 0.8f));
    paintChildren(p);
    poll();
  }
 private:
  std::shared_ptr<TrackEditor> self() {
    return std::static_pointer_cast<TrackEditor>(shared_from_this());
  }
  vw::TrackEdit changes() const {
    vw::TrackEdit edit;
    if (!m_original) return edit;
    for (size_t i = 0; i < vw::kEditFieldCount; ++i) if (m_inputs[i]) {
      auto value = vw::Narrow(m_inputs[i]->text());
      if (value != m_original->values[i]) edit.fields[i] = value;
    }
    edit.picture = m_picture; return edit;
  }
  bool dirty() const {
    auto edit = changes();
    return edit.picture ||
           std::ranges::any_of(edit.fields, [](auto const& f) { return f.has_value(); });
  }
  void enable(bool on) {
    for (auto& field : m_inputs) if (field) field->setEnabled(on);
    m_art->setEnabled(on && m_original && m_original->artwork);
    m_close->setEnabled(!m_busy);
    m_save->setEnabled(on && dirty());
  }
  void update() {
    if (m_busy || !m_original) return;
    std::string error; bool const valid = vw::ValidateEdit(changes(), error);
    m_save->setEnabled(valid);
    m_status->setText(
        dirty() ? (valid ? Tr(L"Changes are saved into the audio file.") : vw::Widen(error))
                : Tr(L"No changes yet."));
    m_status->resetColor();
  }
  void finishClose() {
    if (m_parentDialog) H()->closePopupsAfter(m_parentDialog);
    else { H()->closePopups(); ShowTrackDetails(m_track); }
  }
  void close() {
    if (m_busy) return;
    if (!dirty()) { finishClose(); return; }
    class DiscardCard : public art_detail::ModalCard {
     public:
      std::function<void()> keep;
      DiscardCard() : ModalCard(Tr(L"Discard changes?"), 400) {}
      bool captureKey(const KeyEvent& e) override {
        if (e.vk == VK_ESCAPE) { if (keep) keep(); return true; }
        return false;
      }
    };
    auto card = std::make_shared<DiscardCard>();
    card->add(DimLabel(Tr(L"Your changes have not been saved to the audio file."), 14, 400));
    auto weak = std::weak_ptr<TrackEditor>(self());
    card->shareModalBackdrop = true;
    card->keep = [weak] { if (auto s = weak.lock()) H()->closePopupsAfter(s.get()); };
    card->add(art_detail::ButtonRow({std::make_shared<Button>(
                                         Tr(L"Keep Editing"),
                                         [weak] {
                                           if (auto s = weak.lock()) H()->closePopupsAfter(s.get());
                                         },
                                         false),
                                     std::make_shared<Button>(
                                         Tr(L"Discard"),
                                         [weak] {
                                           if (auto s = weak.lock()) s->finishClose();
                                         },
                                         true)}));
    H()->showPopup(card, {.x = -1, .y = -1}, true);
  }
  void pickArtwork() {
    if (m_busy || !m_original || !m_original->artwork) return;
    auto files = PickPaths(H()->hwnd(), false, false, true); if (files.empty()) return;
    auto weak = std::weak_ptr<TrackEditor>(self());
    art_detail::ShowImageCropper(
        files.front(),
        [weak](const DecodedImage& image, float x, float y, float side) {
          auto s = weak.lock();
          if (!s) return;
          GUID id{};
          if (FAILED(CoCreateGuid(&id))) return;
          wchar_t name[40]{};
          StringFromGUID2(id, name, 40);
          auto path = std::filesystem::temp_directory_path() /
                      (std::wstring(L"vaporwave-art-") + name + L".png");
          bool const ok = SaveSquarePng(image, x, y, side, path);
          if (ok) {
            std::ifstream in(path, std::ios::binary);
            s->m_picture = std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
            s->m_cover->setBitmap(MakeBitmap(
                H()->gfx(), DecodeImageMemory(s->m_picture->data(), s->m_picture->size(), 180)));
          }
          std::error_code ignored;
          std::filesystem::remove(path, ignored);
          H()->closePopupsAfter(s.get());
          if (!ok) H()->showToast(Tr(L"The artwork could not be prepared."));
          s->update();
        },
        [weak] {
          if (auto s = weak.lock()) H()->closePopupsAfter(s.get());
        });
  }
  void save() {
    if (m_busy || !m_original || !m_save->a11y.enabled) return;
    auto edit = changes(); std::string error;
    if (!vw::ValidateEdit(edit, error)) { m_status->setText(vw::Widen(error)); return; }
    m_busy = true; m_save->setSaving(true); enable(false); m_save->tooltip = Tr(L"Saving...");
    m_status->setText(Tr(L"Preparing and verifying a safe replacement..."));
    m_write = std::async(std::launch::async, [original = *m_original, edit = std::move(edit)] {
      return vw::PrepareTrackEdit(original, edit);
    });
    H()->requestFrame();
  }
  void error(const std::string& text) {
    m_busy = false;
    m_save->setSaving(false);
    m_prepared.reset();
    enable(m_original.has_value());
    update();
    m_save->tooltip = Tr(L"Save Track"); m_status->setText(vw::Widen(text));
  }
  void commit() {
    if (m_closed || !m_prepared) return;
    std::string message;
    bool const current = Ctl().hasCur && Ctl().cur.id == m_track.id;
    if (!m_releasing && current) {
      // Capture transport immediately before the short replacement phase, not before
      // the potentially long copy/hash phase. Wait for decoder ownership to end.
      m_resume = Ctl().audio.playing(); m_position = Ctl().audio.position();
      Ctl().audio.clear(); m_releasing = true; m_releaseAt = NowMs(); return;
    }
    if (m_releasing && !Ctl().audio.decoderReleased() && current) {
      if (NowMs() - m_releaseAt < 3000) return;
      Ctl().audio.load(m_track.path, m_track.durationSec, m_position, m_resume);
      m_releasing = false; error("The playback file could not be released. Try again."); return;
    }
    bool const saved = m_prepared->commit(message);
    if (m_releasing && current)
      Ctl().audio.load(m_track.path, m_track.durationSec, m_position, m_resume);
    m_releasing = false;
    if (!saved) { error(message); return; }
    vw::Track updated;
    if (vw::ReadTrackInfo(vw::PathFromUtf8(m_track.path), updated)) {
      updated.dateAdded = m_track.dateAdded; updated.fromLibrary = m_track.fromLibrary;
      m_track = updated; Ctl().metadataChanged(updated); H()->images().clear();
    }
    m_busy = false; m_prepared.reset();
    if (m_saved) m_saved(m_track);
    H()->showToast(Tr(L"Track updated")); finishClose();
  }
  void poll() {
    if (m_closed || m_queued) return;
    bool const readReady =
        m_read.valid() && m_read.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    bool const writeReady =
        m_write.valid() && m_write.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    if (readReady || writeReady || m_prepared) {
      m_queued = true; auto weak = std::weak_ptr<TrackEditor>(self());
      H()->defer([weak, readReady, writeReady] {
        auto s = weak.lock(); if (!s || s->m_closed) return; s->m_queued = false;
        try {
          if (readReady) {
            s->m_original = s->m_read.get();
            for (size_t i = 0; i < vw::kEditFieldCount; ++i)
              if (s->m_inputs[i]) s->m_inputs[i]->setText(vw::Widen(s->m_original->values[i]));
            s->enable(true); s->update();
          }
          if (writeReady) s->m_prepared = s->m_write.get();
          if (s->m_prepared) s->commit();
        } catch (const std::exception& e) { s->error(e.what()); }
        H()->requestFrame();
      });
    }
    if (m_read.valid() || m_write.valid() || m_prepared) H()->requestFrameAfter(30);
  }
  vw::Track m_track;
  std::optional<vw::EditableTrack> m_original;
  std::optional<std::vector<uint8_t>> m_picture;
  std::future<vw::EditableTrack> m_read;
  std::future<std::unique_ptr<vw::PreparedTrackEdit>> m_write;
  std::unique_ptr<vw::PreparedTrackEdit> m_prepared;
  std::array<std::shared_ptr<TextInput>, vw::kEditFieldCount> m_inputs;
  std::shared_ptr<Label> m_title, m_status;
  std::shared_ptr<IconButton> m_close;
  std::shared_ptr<EditorSaveButton> m_save;
  std::shared_ptr<Button> m_art;
  Widget* m_parentDialog = nullptr;
  std::function<void(const vw::Track&)> m_saved;
  std::shared_ptr<ImageView> m_cover;
  std::shared_ptr<EditorBody> m_body;
  std::shared_ptr<ScrollView> m_scroll;
  bool m_busy = false, m_queued = false, m_closed = false, m_releasing = false, m_resume = false;
  double m_position = 0, m_releaseAt = 0;
};
}
void ShowTrackEditor(const vw::Track& track, Widget* parent,
                     std::function<void(const vw::Track&)> saved) {
  H()->showPopup(std::make_shared<TrackEditor>(track, parent, std::move(saved)), {.x = -1, .y = -1},
                 true);
}
} // namespace cr
