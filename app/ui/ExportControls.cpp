// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "library/TagReader.h"
#include "ui/ArtDialogWidgets.h"
#include "ui/ArtImage.h"
#include "ui/ExportDialog.h"
#include "ui/ExportFileButton.h"
#include "ui/PresetButton.h"
#include "ui/TempoModes.h"
#include "ui/TimeEditor.h"
#include "ui/TrackActions.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <cmath>
#include <format>

namespace cr {
namespace {
std::wstring Time(double seconds) {
  auto const ms = static_cast<int64_t>(std::llround(seconds * 1000));
  return std::format(L"{}:{:02}.{:03}", ms / 60000, (ms / 1000) % 60, ms % 1000);
}
}  // namespace
void ExportDialog::build() {
  m_title = DimLabel(Tr(L"Transformer"), 20, 700);
  add(m_title);
  m_close = std::make_shared<IconButton>(
      L"\xE711", 14.0f, 32.0f, [this] { close(); }, false, L"Segoe Fluent Icons");
  m_close->a11y.name = m_close->tooltip = Tr(L"Close Transformer");
  add(m_close);
  m_content = std::make_shared<Stack>(true);
  m_content->cross = Align::Stretch;
  m_content->spacing = 12;
  m_editable = std::make_shared<Stack>(true);
  m_editable->cross = Align::Stretch;
  m_editable->spacing = 12;
  m_processing = std::make_shared<Stack>(true);
  m_processing->cross = Align::Stretch;
  m_processing->spacing = 16;
  auto const source = std::make_shared<Stack>(false);
  source->spacing = 14;
  auto const image = std::make_shared<ImageView>(10.0f);
  image->width = image->height = 112;
  image->noArt = true;
  auto bytes = vw::ReadCoverBytes(m_options.source);
  if (!bytes.empty())
    image->setBitmap(MakeBitmap(H()->gfx(), DecodeImageMemory(bytes.data(), bytes.size(), 112)));
  source->add(image);
  auto const details = std::make_shared<Stack>(true);
  details->cross = Align::Stretch;
  details->flex = 1;
  details->spacing = 3;
  details->add(DimLabel(vw::Widen(m_options.source.title), 20, 650));
  details->add(DimLabel(vw::Widen(m_options.source.artist), 15, 400));
  details->add(DimLabel(vw::Widen(vw::TechnicalDetails(m_options.source)), 13, 400));
  source->add(details);
  m_processing->add(source);
  auto const note = DimLabel(
      Tr(L"Save a new copy with playback effects. Your original stays unchanged."), 13, 400);
  note->style.trim = false;
  m_processing->add(note);
  buildPreview(m_editable);
  buildProcessing(m_processing);
  add(m_processing);
  m_content->add(m_editable);
  m_status = DimLabel(Tr(L"Preview your edits, then save a new copy."), 12.5f, 400);
  m_status->style.trim = false;
  add(m_status);
  m_save = std::make_shared<ExportFileButton>(true, [this] { chooseFormat(); });
  add(m_save);
  m_cancel =
      std::make_shared<Button>(Tr(L"Cancel Export"), [this] { m_progress->cancel.store(true); });
  m_cancel->visible = false;
  m_cancel->height = 30;
  m_cancel->width = 108;
  add(m_cancel);
  m_show = std::make_shared<IconButton>(
      L"\xE838", 17.0f, 32.0f, [this] { ShowTrackInExplorer(vw::PathToUtf8(m_savedPath)); }, false,
      L"Segoe Fluent Icons");
  m_show->a11y.name = m_show->tooltip = Tr(L"Show Saved Copy in Explorer");
  m_show->visible = false;
  add(m_show);
  add(m_content);
}
void ExportDialog::buildPreview(const std::shared_ptr<Stack>& content) {
  m_wave = std::make_shared<ExportWaveform>();
  m_wave->duration = m_wave->end = m_options.end;
  m_wave->changed = [this](double a, double b) { range(a, b); };
  m_wave->seek = [this](double at) { seek(at); };
  content->add(
      SwitchRow(Tr(L"Trim Audio"), Tr(L"Choose the part to keep."), false, [this](bool on) {
        if (!m_busy) setTrim(on);
      }));
  auto const loop =
      SwitchRow(Tr(L"Loop Selection"), Tr(L"Repeat the selected region during preview."), false,
                [this](bool on) { m_loop = on; });
  m_loopReveal = std::make_shared<Reveal>(loop);
  content->add(m_loopReveal);
  content->add(m_wave);
  auto const zoom = std::make_shared<ExportChoices>(
      std::vector<std::wstring>{Tr(L"Full Track"), L"2x", L"4x", L"8x"}, [this](int i) {
        m_wave->setZoom(static_cast<double>(1U << static_cast<unsigned>(i)));
        invalidate();
      });
  zoom->select(0);

  auto const row = std::make_shared<Stack>(false);
  m_previewRow = row;
  row->spacing = 6;
  row->cross = Align::Center;
  m_play = std::make_shared<IconButton>(L"", 20.0f, 36.0f, [this] { preview(); }, true);
  m_play->enableMorph(false);
  m_play->a11y.name = m_play->tooltip = Tr(L"Play Preview");
  row->add(m_play);
  m_compare =
      std::make_shared<ExportChoices>(std::vector<std::wstring>{Tr(L"Original"), Tr(L"Processed")},
                                      [this](int mode) { previewMode(mode); });
  m_compare->select(1);
  row->add(m_compare);
  m_playCopy = std::make_shared<PresetButton>(Tr(L"Play Copy"), [this] { playCopy(); });
  m_playCopy->setCompact(true);
  m_playCopy->width = 96;
  m_playCopy->height = 36;
  m_playCopy->tooltip = Tr(L"Play the saved copy without applying effects again");
  m_copyReveal = std::make_shared<Reveal>(m_playCopy);
  m_copyReveal->width = 96;
  row->add(m_copyReveal);
  auto const volume = std::make_shared<Slider>();
  volume->width = 80;
  volume->animateClicks = true;
  volume->setValue(m_volume);
  volume->a11y.name = Tr(L"Preview Volume");
  m_mute = std::make_shared<VolumeButton>(18.0f, 30.0f, [this, volume] {
    if (m_volume > 0) {
      m_restoreVolume = m_volume;
      m_volume = 0;
    } else
      m_volume = m_restoreVolume > 0 ? m_restoreVolume : .8f;
    volume->animateValue(m_volume, 150);
    m_preview->setVolume(m_volume);
    m_mute->setLevel(m_volume);
  });
  m_mute->setLevel(m_volume);
  m_mute->tooltip = m_mute->a11y.name = Tr(L"Mute Preview");
  row->add(m_mute);
  volume->onChange = [this](float value, bool) {
    m_volume = value;
    m_preview->setVolume(value);
    m_mute->setLevel(value);
  };
  row->add(volume);

  auto const trim = std::make_shared<Stack>(false);
  m_trimRow = trim;
  trim->cross = Align::Center;
  trim->spacing = 8;
  for (int i = 0; i < 2; ++i) {
    auto const field = std::make_shared<TextInput>(L"m:ss.mmm");
    field->searchIcon = false;
    field->centered = true;
    field->height = 36;
    field->width = 100;
    field->a11y.name = i == 0 ? Tr(L"Trim Start") : Tr(L"Trim End");
    field->padActivate =
        [this, weak = std::weak_ptr<TextInput>(field)](const std::shared_ptr<Widget>& parent) {
          if (auto const target = weak.lock()) ShowTimeEditor(target, parent, m_wave->duration);
        };
    field->onSubmit = [this](const std::wstring&) { readRange(); };
    field->onChange = [this](const std::wstring&) { readRange(false); };
    if (i == 0)
      m_start = field;
    else
      m_end = field;
    if (i == 1) trim->add(std::make_shared<Spacer>(0.0f, 0.0f, 1.0f));
    auto const column = std::make_shared<Stack>(true);
    column->spacing = 4;
    auto const label = DimLabel(i == 0 ? Tr(L"Start") : Tr(L"End"), 12, 500);
    label->style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
    label->width = 100;
    column->add(label);
    column->add(field);
    if (i == 0) trim->add(column);
    auto const set =
        std::make_shared<Button>(i == 0 ? Tr(L"Set Start") : Tr(L"Set End"), [this, i] {
          leaveCopy();
          double const at = m_device ? m_preview->position() : m_wave->position;
          if (i == 0)
            range(at, m_options.end);
          else
            range(m_options.start, at);
        });
    set->tooltip = Tr(L"Use the preview playhead");
    set->margin.t = 20;
    trim->add(set);
    if (i == 1) trim->add(column);
  }
  auto const trimBody = std::make_shared<Stack>(true);
  trimBody->cross = Align::Stretch;
  trimBody->spacing = 6;
  trimBody->add(trim);
  auto const help = DimLabel(Tr(L"Drag the handles or enter trim times as m:ss.mmm."), 12, 400);
  help->style.align = DWRITE_TEXT_ALIGNMENT_CENTER;
  trimBody->add(help);
  m_trimReveal = std::make_shared<Reveal>(trimBody);
  content->add(m_trimReveal);
  content->add(zoom);
  content->add(row);
  m_start->setText(Time(0));
  m_end->setText(Time(m_options.end));
}
void ExportDialog::buildProcessing(const std::shared_ptr<Stack>& content) {
  m_link = std::make_shared<IconButton>(
      L"\xE71B", 16.0f, 30.0f,
      [this] {
        if (m_busy) return;
        m_linked = !m_linked;
        m_link->setActive(m_linked);
      },
      false, L"Segoe Fluent Icons");
  m_link->a11y.name = m_link->tooltip = Tr(L"Link Speed and Pitch");
  content->add(SectionHead(L"\xE945", Tr(L"Playback Effects"), m_link));
  auto choices = std::make_shared<PresetRow>();
  choices->gap = 6;
  choices->rowHeight = 36;
  const wchar_t* names[] = {TrP(L"Slowed"), TrP(L"Mellow"),    TrP(L"Normal"),
                            TrP(L"Rush"),   TrP(L"Nightcore"), TrP(L"Custom")};
  for (int i = 0; i < 6; ++i) {
    auto const button = std::make_shared<PresetButton>(names[i], [this, i] { preset(i); });
    if (i == 3) {
      content->add(choices);
      choices = std::make_shared<PresetRow>();
      choices->gap = 6;
      choices->rowHeight = 36;
    }
    choices->add(button);
    m_presets.push_back(button);
  }
  content->add(choices);
  auto const format = [](double x) { return std::format(L"{:.2f}x", x); };
  m_speed =
      std::make_shared<SliderRow>(L"\xE916", Tr(L"Speed"), .5, 2, .05, 1, format, [this](double x) {
        values(static_cast<float>(x),
               m_linked ? std::min(1.5f, static_cast<float>(x)) : m_options.pitch);
      });
  m_pitch = std::make_shared<SliderRow>(
      L"\xE8D6", Tr(L"Pitch"), .5, 1.5, .05, 1, format, [this](double x) {
        values(m_linked ? static_cast<float>(x) : m_options.speed, static_cast<float>(x));
      });
  m_speed->animatePointerClicks(true);
  m_pitch->animatePointerClicks(true);
  content->add(m_speed);
  content->add(m_pitch);
  preset(2);
}
}  // namespace cr
