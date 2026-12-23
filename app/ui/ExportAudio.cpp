// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "ui/ExportAudio.h"

#include "audio/ExportNaming.h"
#include "core/App.h"
#include "core/ExportJobs.h"
#include "core/Pickers.h"
#include "ui/ExportDialog.h"
#include "ui/TempoModes.h"
#include "util/I18n.h"
#include "util/Log.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

namespace cr {
namespace {
std::wstring Time(double seconds) {
  auto const ms = static_cast<int64_t>(std::llround(seconds * 1000));
  return std::format(L"{}:{:02}.{:03}", ms / 60000, (ms / 1000) % 60, ms % 1000);
}
bool Parse(const std::wstring& text, double& value) {
  auto const colon = text.find(L':');
  try {
    size_t used = 0;
    if (text.empty()) return false;
    if (colon == std::wstring::npos) {
      value = std::stod(text, &used);
      return used == text.size() && std::isfinite(value) && value >= 0;
    }
    auto const minutes = std::stoll(text.substr(0, colon), &used);
    if (used != colon || minutes < 0) return false;
    auto const seconds = std::stod(text.substr(colon + 1), &used);
    value = static_cast<double>(minutes) * 60 + seconds;
    return used == text.size() - colon - 1 && std::isfinite(seconds) && seconds >= 0 &&
           seconds < 60;
  } catch (...) {
    return false;
  }
}
// What a freshly opened dialog exports: the whole track with the listener's protection settings.
vw::ExportOptions InitialOptions(vw::Track track) {
  vw::ExportOptions options;
  options.source = std::move(track);
  options.end = options.source.durationSec;
  options.protection = vw::Settings::protection();
  return options;
}
}  // namespace
ExportDialog::ExportDialog(vw::Track track, Widget* parent)
    : m_options(InitialOptions(std::move(track))),
      m_parentDialog(parent),
      m_trimEnd(m_options.end),
      m_cleanEnd(m_options.end),
      m_volume(Ctl().audio.volume()),
      m_restoreVolume(m_volume > 0 ? m_volume : .85f) {
  shareModalBackdrop = true;
  a11y.role = Role::Pane;
  a11y.name = Tr(L"Transformer");
  m_preview->setProtectionSettings(m_options.protection);

  m_preview->setVolume(m_volume);
  build();
  range(0, m_options.end);

  m_waveJob = std::async(std::launch::async, [this] {
    return vw::ReadExportWaveform(m_options.source, m_cancelWave,
                                  [this](const vw::ExportEnvelope& data) {
                                    std::scoped_lock const lock(m_waveMutex);
                                    m_waveUpdate = data;
                                  });
  });
}
ExportDialog::~ExportDialog() {
  m_cancelWave.store(true);
  m_progress->cancel.store(true);
  try {
    if (m_device) m_preview->shutdown();
    // The waveform worker reads the cancellation member, so join before members are destroyed.
    if (m_waveJob.valid()) m_waveJob.wait();
  } catch (const std::exception& error) {
    vw::Log("export dialog did not close cleanly: {}", error.what());
  }
}
bool ExportDialog::captureKey(const KeyEvent& event) {
  if (event.vk == VK_ESCAPE) {
    close();
    return true;
  }
  if (m_busy && event.vk != VK_TAB) {
    for (auto const* node = H()->focus(); node != nullptr; node = node->parent()) {
      if (node == m_previewRow.get()) break;
      if (node == m_editable.get() || node == m_processing.get()) return true;
    }
  }
  if (event.vk == VK_SPACE && dynamic_cast<TextInput*>(H()->focus()) == nullptr) {
    preview();
    return true;
  }
  return false;
}
void ExportDialog::popupClosed() {
  if (m_closed) return;
  returnPlayback();
  m_closed = true;
  m_cancelWave.store(true);
  m_progress->cancel.store(true);
  m_preview->pause();
}
void ExportDialog::focusInitial() {
  H()->setFocus(m_close.get());
  if (Ctl().hasCur && Ctl().cur.path == m_options.source.path) {
    bool const playing = Ctl().audio.playing();
    m_wave->position = std::clamp(Ctl().audio.position(), 0.0, m_options.end);
    m_handoff = playing;
    m_playWhenReady = playing;
    if (playing) startPreviewDevice();
  }
}
void ExportDialog::status(const std::wstring& text) {
  if (m_status) m_status->setText(text);
}
void ExportDialog::preset(int index) {
  if (m_busy) return;
  if (index == 5) {
    m_options.variant = vw::ExportVariant::Automatic;
    for (int i = 0; i < 6; ++i)
      m_presets[static_cast<size_t>(i)]->setActive(i == 5);
    return;
  }
  m_reference = index;
  auto const p = TempoPresetAt(TempoChipPreset(index));
  values(p.speed, p.pitch);
}
void ExportDialog::values(float speed, float pitch) {
  if (m_busy) return;
  leaveCopy();
  m_options.speed = std::clamp(speed, .5f, 2.0f);
  m_options.pitch = std::clamp(pitch, .5f, 1.5f);
  int active = 5;
  for (int i = 0; i < 5; ++i) {
    auto const p = TempoPresetAt(TempoChipPreset(i));
    if (IsTempo(m_options.speed, m_options.pitch, p.speed, p.pitch)) active = i;
  }
  m_selectedPreset = active;
  m_options.variant = vw::ExportVariant::Automatic;
  if (active < 2)
    m_options.variant = vw::ExportVariant::Slowed;
  else if (active == 3 || active == 4)
    m_options.variant = vw::ExportVariant::SpedUp;
  if (active != 5) m_reference = active;
  auto const reference = TempoPresetAt(TempoChipPreset(m_reference));
  m_speed->setDefault(reference.speed);
  m_pitch->setDefault(reference.pitch);
  m_speed->set(m_options.speed, true);
  m_pitch->set(m_options.pitch, true);
  for (int i = 0; i < 6; ++i)
    m_presets[static_cast<size_t>(i)]->setActive(i == active);
  if (m_device && !m_original) {
    m_preview->setSpeed(m_options.speed);
    m_preview->setPitch(m_options.pitch);
  }
  updateCopy();
  range(m_options.start, m_options.end, false);
}
void ExportDialog::range(double start, double end, bool updateFields) {
  if (m_busy) return;
  double const duration = m_options.source.durationSec;
  if (!std::isfinite(start) || !std::isfinite(end) || start < 0 || end > duration + .001 ||
      end - start < .01) {
    status(Tr(L"Choose a start before the end, within the track duration."));
    return;
  }
  if (std::abs(start - m_options.start) > .0005 || std::abs(end - m_options.end) > .0005)
    leaveCopy();
  m_options.start = start;
  m_options.end = std::min(end, duration);
  m_wave->start = start;
  m_wave->end = m_options.end;
  m_wave->position = std::clamp(m_wave->position, start, m_options.end);
  if (m_trim) {
    m_trimStart = start;
    m_trimEnd = m_options.end;
  }
  updateCopy();
  if (updateFields) {
    m_start->setText(Time(start));
    m_end->setText(Time(m_options.end));
  }
  if (m_device && (m_preview->position() < start || m_preview->position() >= end)) seek(start);
  invalidate();
}
void ExportDialog::readRange(bool normalize) {
  if (!m_start || !m_end) return;
  double start = 0, end = 0;
  if (!Parse(m_start->text(), start) || !Parse(m_end->text(), end)) {
    if (normalize) status(Tr(L"Enter trim times as m:ss.mmm, or as seconds."));
    return;
  }
  if (normalize || (start >= 0 && end <= m_options.source.durationSec && end - start >= .01))
    range(start, end, normalize);
}
bool ExportDialog::prepareRange() {
  if (!m_trim) return true;
  double a = 0, b = 0;
  if (!Parse(m_start->text(), a) || !Parse(m_end->text(), b) || a < 0 ||
      b > m_options.source.durationSec + .001 || b - a < .01) {
    status(Tr(L"Enter a valid trim range before exporting."));
    return false;
  }
  range(a, b);
  return true;
}
void ExportDialog::save() {
  if (m_busy) return;
  if (!prepareRange()) return;
  // the picker wants the extension without its dot
  const auto* const ext = vw::ExportExtension(m_options.format) + 1;
  auto const destination = PickAudioDestination(H()->hwnd(), vw::ExportFilename(m_options), ext);
  if (destination.empty()) return;
  m_options.destination = destination;
  m_options.protection = vw::Settings::protection();
  if (!BackgroundExports().start(m_options)) {
    H()->showToast(Tr(L"An audio export is already running. Wait for it or cancel it first."));
    return;
  }
  // The job owns its snapshot and progress independently of all modal lifetimes.
  H()->closePopups();
  m_prompt.reset();
  Widget::invalidateLayout();
}

void ExportDialog::complete() {
  bool succeeded = false;
  m_busy = false;
  m_cancelPresence.animateTo(0, 160);
  m_wave->enabled = true;
  m_start->setEnabled(true);
  m_end->setEnabled(true);
  m_save->setEnabled(true);
  try {
    auto const result = m_job.get();
    if (result.cancelled)
      status(Tr(L"Export cancelled. The original is unchanged."));
    else {
      m_saved = true;
      succeeded = true;
      leaveCopy();
      m_cleanSpeed = m_exported.speed;
      m_cleanPitch = m_exported.pitch;
      m_cleanStart = m_exported.start;
      m_cleanEnd = m_exported.end;
      m_savedPath = result.path;
      m_savedDuration = vw::ExportDuration(m_exported);
      m_savedStart = m_exported.start;
      m_savedSpeed = m_exported.speed;
      m_show->visible = true;
      m_showPresence.animateTo(1, 180);
      m_copyReveal->setOpen(true);
      updateCopy();
      auto saved = Tr(L"New copy saved. Your original is unchanged.");
      if (result.clippedSamples != 0u)
        saved = Tr(L"Copy saved. Some processed peaks exceeded full scale and were clipped.");
      else if (result.correctedFraction > 0)
        saved = Tr(L"New copy saved with local MP3 peak protection. Your original is unchanged.");
      status(saved);
    }
  } catch (const vw::Mp3ProtectionError& e) {
    status(vw::Widen(e.what()));
    m_saveAndClose = false;
    H()->defer([this] { mp3ProtectionChoice(); });
  } catch (const std::exception& e) {
    status(vw::Widen(e.what()));
  }
  invalidateLayout();
  if (m_closeAfter) {
    m_closeAfter = false;
    close();
  } else if (succeeded && m_saveAndClose)
    dismiss();
}
void ExportDialog::poll() {
  if (m_closed) return;
  preparePreview();
  {
    std::scoped_lock const lock(m_waveMutex);
    if (!m_waveUpdate.peaks.empty()) {
      m_wave->setEnvelope(std::move(m_waveUpdate.peaks), std::move(m_waveUpdate.energy));
      m_waveUpdate = {};
    }
  }
  // Decoder EOF can precede the metadata duration (for example, gapless MP3).
  // Rewind using the transport event rather than waiting for the displayed hint.
  if (m_device && m_preview->consumeTrackEnded()) {
    if (m_preview->consumeLoadFailed())
      status(Tr(L"Could not read the preview audio."));
    else {
      m_preview->seek(m_copyPlayback ? 0 : m_options.start);
      if (!m_copyPlayback && m_trim && m_loop) m_preview->play();
    }
  }
  if (!m_busy) m_options.protection = vw::Settings::protection();
  if (!m_copyPlayback) m_preview->setProtectionSettings(vw::Settings::protection());
  if (m_device && m_preview->playing() && Ctl().audio.playing()) {
    if (Ctl().hasCur && Ctl().cur.path == m_options.source.path)
      takePlayback();
    else {
      m_preview->pause();
      m_controlsMain = false;
    }
  }
  if (m_device && m_preview->playing() && !m_copyPlayback) {
    if (Ctl().audio.playing()) takePlayback();
    double const at = m_preview->position();
    if (at >= m_options.end) {
      if (m_trim && m_loop)
        m_preview->seek(m_options.start);
      else {
        m_preview->pause();
        m_preview->seek(m_options.start);
      }
    }
    m_wave->position = at;
  }
  m_play->setPlaying(m_device && m_preview->playing());
  if (m_copyPlayback)
    m_wave->position = std::clamp(m_savedStart + m_preview->position() * m_savedSpeed, 0.0,
                                  m_options.source.durationSec);

  if (m_busy)
    status(m_progress->checkingPeaks.load()
               ? Tr(L"Checking MP3 peaks...")
               : Fmt(L"Exporting... {:.0f}%", m_progress->fraction.load() * 100));
  bool const waveReady =
      m_waveJob.valid() && m_waveJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
  bool const done =
      m_job.valid() && m_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
  if (!m_deferred && (waveReady || done)) {
    m_deferred = true;
    auto const weak =
        std::weak_ptr<ExportDialog>(std::static_pointer_cast<ExportDialog>(shared_from_this()));
    H()->defer([weak, waveReady, done] {
      auto const s = weak.lock();
      if (!s || s->m_closed) return;
      s->m_deferred = false;
      if (waveReady) {
        try {
          auto envelope = s->m_waveJob.get();
          if (!envelope.peaks.empty())
            s->m_wave->setEnvelope(std::move(envelope.peaks), std::move(envelope.energy));
        } catch (...) {
          s->status(Tr(L"Waveform unavailable. Preview and trim controls still work."));
        }
      }
      if (done) s->complete();
      Widget::invalidate();
    });
  }
  if (m_device && m_preview->playing())
    H()->requestFrame();
  else if (m_busy || m_waveJob.valid() || m_deviceJob.valid() || m_pendingStart || m_playWhenReady)
    H()->requestFrameAfter(m_pendingStart ? 5 : 16);
}
void ShowExportAudio(const vw::Track& track, Widget* parent) {
  if (!vw::CanExportAudio(track)) return;
  if ((track.channels != 1 && track.channels != 2) || track.durationSec <= 0) {
    H()->showToast(Tr(L"Export Audio supports mono and stereo tracks with a known duration."));
    return;
  }
  auto const dialog = std::make_shared<ExportDialog>(track, parent);
  H()->showPopup(dialog, {.x = -1, .y = -1}, true);
  dialog->focusInitial();
}
}  // namespace cr
