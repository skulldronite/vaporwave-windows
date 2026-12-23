// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/ExportNaming.h"
#include "core/ExportJobs.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ExportDialog.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <cmath>
#include <format>

namespace cr {
namespace {
class ExportPrompt : public art_detail::ModalCard {
 public:
  explicit ExportPrompt(const std::wstring& title) : ModalCard(title, 500) {
    shareModalBackdrop = true;
    dimPreviousPopup = true;
  }
  void refresh(const std::wstring& title) {
    H()->setFocus(nullptr);
    clearChildren();
    a11y.name = title;
    add(DimLabel(title, 20, 700));
    m_content.set(0);
    m_content.animateTo(1, 150);
    invalidateLayout();
  }
  Size measure(Size avail) override {
    auto size = ModalCard::measure(avail);
    if (m_heightTarget == 0)
      m_height.set(size.h);
    else if (std::abs(size.h - m_heightTarget) > .1f)
      m_height.animateTo(size.h, 180);
    m_heightTarget = size.h;
    size.h = m_height.value();
    return size;
  }
  void paint(Painter& p) override {
    p.fillRound(localBounds(), 22, Pal().container);
    p.strokeRound(localBounds(), 22, 1, Pal().outlineVar);
    p.pushOpacity(m_content.value(), localBounds());
    p.pushClip(localBounds());
    paintChildren(p);
    p.popClip();
    p.popOpacity();
    if (m_content.moving()) invalidate();
    if (m_height.moving()) invalidateLayout();
  }
  AnimatedFloat m_content{1};
  AnimatedFloat m_height{0};
  float m_heightTarget = 0;
  std::function<void()> cancel;
  bool captureKey(const KeyEvent& e) override {
    if (e.vk != VK_ESCAPE) return false;
    if (cancel) cancel();
    return true;
  }
};
}  // namespace
bool ExportDialog::dirty() const {
  if (m_trim) {
    auto const time = [](double seconds) {
      auto const ms = static_cast<int64_t>(std::llround(seconds * 1000));
      return std::format(L"{}:{:02}.{:03}", ms / 60000, (ms / 1000) % 60, ms % 1000);
    };
    if (m_start->text() != time(m_cleanStart) || m_end->text() != time(m_cleanEnd)) return true;
  }
  return std::abs(m_options.speed - m_cleanSpeed) > .001f ||
         std::abs(m_options.pitch - m_cleanPitch) > .001f ||
         std::abs(m_options.start - m_cleanStart) > .0005 ||
         std::abs(m_options.end - m_cleanEnd) > .0005;
}
void ExportDialog::dismiss() {
  if (m_parentDialog != nullptr)
    H()->closePopupsAfter(m_parentDialog);
  else
    H()->closePopups();
}
void ExportDialog::close() {
  if (m_busy) {
    m_progress->cancel.store(true);
    m_closeAfter = true;
    status(Tr(L"Cancelling export..."));
    return;
  }
  if (!dirty()) {
    dismiss();
    return;
  }
  bool const reuse = m_prompt != nullptr;
  auto const card = reuse ? std::static_pointer_cast<ExportPrompt>(m_prompt)
                          : std::make_shared<ExportPrompt>(Tr(L"Save Your Changes?"));
  if (reuse) card->refresh(Tr(L"Save Your Changes?"));
  m_prompt = card;
  auto const keep = [this] {
    H()->closePopupsAfter(this);
    m_prompt.reset();
  };
  card->cancel = keep;
  auto const note =
      DimLabel(Tr(L"You have unsaved audio edits. Save a new copy or keep editing."), 14, 400);
  note->style.trim = false;
  card->add(note);
  card->add(art_detail::ButtonRow(
      {std::make_shared<Button>(Tr(L"Discard Changes"), [this] { dismiss(); }),
       std::make_shared<Button>(Tr(L"Keep Editing"), keep),
       std::make_shared<Button>(
           Tr(L"Save New Copy"), [this] { H()->defer([this] { chooseFormat(true); }); }, true)}));
  if (!reuse) H()->showPopup(card, {.x = -1, .y = -1}, true);
}
void ExportDialog::chooseFormat(bool closing) {
  if (BackgroundExports().busy()) {
    H()->showToast(
        Tr(L"An audio export is already running. You can cancel it below the search bar."));
    return;
  }
  if (m_busy || !prepareRange()) return;
  m_saveAndClose = closing;
  bool const unchanged = !vw::HasExportEdits(m_options);
  bool const flac = vw::EqualsNoCase(m_options.source.format, "FLAC");
  bool const wav = vw::EqualsNoCase(m_options.source.format, "WAV");
  bool const mp3 = vw::EqualsNoCase(m_options.source.format, "MP3");
  auto title = flac || wav ? Tr(L"Save This Copy as MP3?") : Tr(L"Save This Copy as FLAC?");
  if (unchanged) title = Tr(L"Save a Lossless Copy");
  bool const reuse = m_prompt != nullptr;
  auto const card = reuse ? std::static_pointer_cast<ExportPrompt>(m_prompt)
                          : std::make_shared<ExportPrompt>(title);
  if (reuse) card->refresh(title);
  m_prompt = card;
  card->cancel = [this, closing] {
    if (closing)
      H()->defer([this] { close(); });
    else {
      H()->closePopupsAfter(this);
      m_prompt.reset();
    }
  };
  auto original = vw::ExportFormat::Mp3;
  std::wstring name = L"MP3";
  if (flac) {
    original = vw::ExportFormat::Flac;
    name = L"FLAC";
  } else if (wav) {
    original = vw::ExportFormat::Wave;
    name = L"WAV";
  }
  auto const note = DimLabel(
      flac || wav
          ? Fmt(L"Save a smaller copy as MP3, or keep {} for full-quality audio.", name)
          : Tr(L"FLAC preserves your edited audio at full quality, but may create a larger file."
               L" You can also keep the original MP3 format."),
      14, 400);
  if (!flac && !wav && !mp3)
    note->setText(
        Tr(L"FLAC preserves your edited audio at full quality, but may create a larger "
           L"file. Original-format encoding is not available for this source."));
  if (unchanged)
    note->setText(
        Tr(L"No edits have been made. You can still save a lossless copy as FLAC or WAV."));
  note->style.trim = false;
  card->add(note);
  auto const titleGroup = std::make_shared<Stack>(true);
  titleGroup->spacing = 6;
  titleGroup->cross = Align::Stretch;
  titleGroup->add(DimLabel(Tr(L"Track Title"), 13, 600));
  auto const field = std::make_shared<TextInput>(Tr(L"Track Title"));
  field->searchIcon = false;
  field->setText(vw::Widen(vw::ExportTitle(m_options)));
  titleGroup->add(field);
  titleGroup->add(DimLabel(Tr(L"The filename is chosen separately in the next window."), 12, 400));
  auto const error =
      std::make_shared<Reveal>(DimLabel(Tr(L"Enter a track title to continue."), 12, 500));
  titleGroup->add(error);
  card->add(titleGroup);
  field->onChange = [this, error](const std::wstring& text) {
    m_options.title = vw::Narrow(text);
    if (text.find_first_not_of(L" \t\r\n") != std::wstring::npos) error->setOpen(false);
  };
  auto const choose = [this, field, error](vw::ExportFormat format) {
    auto text = field->text();
    auto const first = text.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) {
      error->setOpen(true);
      field->focusField();
      return;
    }
    text = text.substr(first, text.find_last_not_of(L" \t\r\n") - first + 1);
    if (m_options.title || vw::Narrow(text) != vw::ExportTitle(m_options))
      m_options.title = vw::Narrow(text);
    field->setText(text);
    H()->defer([this, format] { saveFormat(format); });
  };
  std::vector<std::shared_ptr<Button>> buttons;
  buttons.push_back(std::make_shared<Button>(Tr(L"Cancel"), card->cancel));
  if (unchanged) {
    buttons.push_back(std::make_shared<Button>(
        Tr(L"Save as FLAC"), [choose] { choose(vw::ExportFormat::Flac); }, true));
    buttons.push_back(std::make_shared<Button>(
        Tr(L"Save as WAV"), [choose] { choose(vw::ExportFormat::Wave); }, true));
  } else {
    if (flac || wav || mp3)
      buttons.push_back(std::make_shared<Button>(
          Fmt(L"Keep {}", name), [choose, original] { choose(original); }, flac || wav));
    buttons.push_back(std::make_shared<Button>(
        flac || wav ? Tr(L"Save as MP3") : Tr(L"Save as FLAC"),
        [choose, flac, wav] {
          choose(flac || wav ? vw::ExportFormat::Mp3 : vw::ExportFormat::Flac);
        },
        !flac && !wav));
  }
  card->add(art_detail::ButtonRow(buttons));
  if (!reuse) H()->showPopup(card, {.x = -1, .y = -1}, true);
}
void ExportDialog::mp3ProtectionChoice() {
  if (m_closed) return;
  auto const card = std::make_shared<ExportPrompt>(Tr(L"Keep Your Processed Audio"));
  m_prompt = card;
  auto const keep = [this] {
    H()->closePopupsAfter(this);
    m_prompt.reset();
  };
  card->cancel = keep;
  auto const note =
      DimLabel(Tr(L"This MP3 needs more peak correction than our transparent export limit "
                  L"allows. Save as FLAC to keep your processed audio, or return to editing."),
               14, 400);
  note->style.trim = false;
  card->add(note);
  card->add(art_detail::ButtonRow(
      {std::make_shared<Button>(Tr(L"Keep Editing"), keep),
       std::make_shared<Button>(
           Tr(L"Save as FLAC"),
           [this] { H()->defer([this] { saveFormat(vw::ExportFormat::Flac); }); }, true)}));
  H()->showPopup(card, {.x = -1, .y = -1}, true);
}
void ExportDialog::saveFormat(vw::ExportFormat format) {
  m_options.format = format;
  bool const pcm = vw::EqualsNoCase(m_options.source.format, "FLAC") ||
                   vw::EqualsNoCase(m_options.source.format, "WAV");
  m_options.bits = pcm && m_options.source.bitDepth > 0 ? m_options.source.bitDepth : 24;
  m_options.mp3Quality = 1;
  m_options.mp3Bitrate = vw::EqualsNoCase(m_options.source.format, "MP3")
                             ? std::clamp(m_options.source.bitrateKbps, 8, 320)
                             : 320;
  save();
}
}  // namespace cr
