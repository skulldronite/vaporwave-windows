// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "core/App.h"
#include "ui/ExportDialog.h"
#include "util/Apartment.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace cr {
void ExportDialog::takePlayback() {
  if (!Ctl().hasCur || Ctl().cur.path != m_options.source.path) {
    m_controlsMain = false;
    Ctl().audio.pause();
    return;
  }
  if (m_controlsMain && Ctl().audio.seekRevision() != m_returnRevision) {
    m_controlsMain = false;
    m_preview->pause();
    return;
  }
  m_controlsMain = true;
  m_returnRevision = Ctl().audio.seekRevision();
  Ctl().audio.pause();
}
void ExportDialog::returnPlayback() {
  if (!m_controlsMain || !m_device || !m_preview->hasTrack() || !Ctl().hasCur ||
      Ctl().cur.path != m_options.source.path || Ctl().audio.playing() ||
      Ctl().audio.seekRevision() != m_returnRevision)
    return;
  double at = m_preview->position();
  if (m_copyPlayback) at = m_savedStart + at * m_savedSpeed;
  bool const playing = m_preview->playing();
  m_preview->pause();
  Ctl().seekTo(std::clamp(at, 0.0, m_options.source.durationSec));
  if (playing) Ctl().audio.play();
  m_controlsMain = false;
}
void ExportDialog::startPreviewDevice() {
  if (m_device || m_deviceJob.valid()) return;
  // The task owns the engine; closing during startup cannot wait on device setup.
  std::packaged_task<bool()> init([audio = m_preview] {
    const vw::ComApartment apartment;
    return audio->init();
  });
  m_deviceJob = init.get_future();
  std::thread(std::move(init)).detach();
}
void ExportDialog::preparePreview() {
  if (m_deviceJob.valid() &&
      m_deviceJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    try {
      m_device = m_deviceJob.get();
    } catch (...) {
      m_device = false;
    }
    if (!m_device) {
      m_playWhenReady = m_handoff = false;
      m_pendingCopy = false;
      status(Tr(L"Could not open the preview audio output. Main playback is unchanged."));
    }
  }
  if (m_device && m_pendingCopy) {
    m_pendingCopy = false;
    playCopy();
  }
  if (!m_device || !m_playWhenReady) return;
  if (m_handoff &&
      (!Ctl().hasCur || Ctl().cur.path != m_options.source.path || !Ctl().audio.playing())) {
    m_handoff = m_playWhenReady = m_pendingStart = false;
    return;
  }
  if (!m_pendingStart) {
    m_preview->setSpeed(m_original ? 1 : m_options.speed);
    m_preview->setPitch(m_original ? 1 : m_options.pitch);
    m_handoffTarget =
        m_handoff
            ? std::min(m_options.end, Ctl().audio.position() + m_handoffLead * Ctl().audio.speed())
            : std::clamp(m_wave->position, m_options.start, m_options.end);
    m_preview->load(m_options.source.path, m_options.source.durationSec, m_handoffTarget, false);
    m_pendingStart = true;
  }
  if (m_preview->consumeLoadFailed()) {
    m_handoff = m_playWhenReady = m_pendingStart = false;
    status(Tr(L"Could not read preview audio. Main playback is unchanged."));
    return;
  }
  if (!m_preview->readyToPlay()) return;
  if (m_handoff) {
    double const at = Ctl().audio.position();
    if (at < m_handoffTarget) return;
    if (at > m_handoffTarget + .04) {
      m_handoffLead = std::min(1.0, m_handoffLead * 2);
      m_handoffTarget = std::min(m_options.end, at + m_handoffLead * Ctl().audio.speed());
      m_preview->seek(m_handoffTarget);
      return;
    }
    m_wave->position = m_handoffTarget;
  }
  takePlayback();
  m_preview->play();
  m_handoff = m_playWhenReady = m_pendingStart = false;
}
void ExportDialog::previewMode(int mode) {
  m_original = mode == 0;
  updateCopy();
  if (!m_device) return;
  leaveCopy();
  m_preview->setSpeed(m_original ? 1 : m_options.speed);
  m_preview->setPitch(m_original ? 1 : m_options.pitch);
  // Parameter ramps preserve the running decoder and source clock without a seek/flush.
}
void ExportDialog::leaveCopy() {
  m_pendingCopy = false;
  if (!m_copyPlayback) return;
  double const at = std::clamp(m_savedStart + m_preview->position() * m_savedSpeed, m_options.start,
                               m_options.end);
  bool const playing = m_preview->playing();
  m_preview->pause();
  m_copyPlayback = false;
  m_preview->setProtectionSettings(vw::Settings::protection());
  m_compare->select(m_original ? 0 : 1);
  m_playCopy->setActive(false);
  m_preview->setSpeed(m_original ? 1 : m_options.speed);
  m_preview->setPitch(m_original ? 1 : m_options.pitch);
  m_preview->load(m_options.source.path, m_options.source.durationSec, at, playing);
}
void ExportDialog::seek(double at) {
  if (m_copyPlayback) {
    m_preview->seek(std::clamp((at - m_savedStart) / m_savedSpeed, 0.0, m_savedDuration));
    return;
  }
  if (m_playWhenReady && m_handoff) {
    // An explicit seek takes precedence over the automatic same-song handoff.
    m_handoff = m_pendingStart = false;
  }
  m_wave->position = at;
  if (m_device) m_preview->seek(std::clamp(at, m_options.start, m_options.end));
  invalidate();
}
void ExportDialog::preview() {
  if (m_pendingCopy) {
    m_pendingCopy = false;
    return;
  }
  if (m_playWhenReady) {
    m_playWhenReady = m_pendingStart = m_handoff = false;
    return;
  }
  if (m_copyPlayback) {
    takePlayback();
    if (!m_preview->playing() && m_preview->position() >= m_savedDuration) m_preview->seek(0);
    m_preview->togglePlay();
    H()->requestFrame();
    return;
  }
  if (!m_device || !m_preview->hasTrack()) {
    startPreviewDevice();
    m_playWhenReady = true;
  } else {
    if (m_preview->position() >= m_options.end) m_preview->seek(m_options.start);
    takePlayback();
    m_preview->togglePlay();
  }
  H()->requestFrame();
}
void ExportDialog::playCopy() {
  if (m_savedPath.empty()) return;
  if (!m_device) {
    startPreviewDevice();
    m_pendingCopy = true;
    status(Tr(L"Preparing the saved copy for playback..."));
    H()->requestFrame();
    return;
  }
  takePlayback();
  if (m_copyPlayback) {
    preview();
    return;
  }
  double const sourceTime = m_preview->position();
  vw::ProtectionSettings bypass;
  bypass.kind = vw::ProtectionKind::Off;
  bypass.enabled = 0;
  bypass.normalSafety = false;
  m_preview->setProtectionSettings(bypass);
  m_preview->setSpeed(1);
  m_preview->setPitch(1);
  m_copyPlayback = true;
  m_compare->select(-1);
  m_playCopy->setActive(true);
  double const at = std::clamp((sourceTime - m_savedStart) / m_savedSpeed, 0.0, m_savedDuration);
  m_preview->load(vw::PathToUtf8(m_savedPath), m_savedDuration, at >= m_savedDuration ? 0 : at,
                  true);
  status(Tr(L"Playing the saved copy. Your original is unchanged."));
  H()->requestFrame();
}
void ExportDialog::updateCopy() {
  if (!m_playCopy || !m_saved) return;
  m_playCopy->setLabel(dirty() ? Tr(L"Last Copy") : Tr(L"Play Copy"));
  m_playCopy->tooltip = dirty() ? Tr(L"Play the last saved copy; your current edits are not saved")
                                : Tr(L"Play the saved copy without applying effects again");
  m_playCopy->a11y.name = dirty() ? Tr(L"Play Last Saved Copy") : Tr(L"Play Copy");
}
void ExportDialog::setTrim(bool on) {
  if (m_trim == on) return;
  if (m_trim) {
    m_trimStart = m_options.start;
    m_trimEnd = m_options.end;
  }
  m_trim = on;
  m_wave->trimming = on;
  m_trimReveal->setOpen(on);
  m_loopReveal->setOpen(on);
  range(on ? m_trimStart : 0, on ? m_trimEnd : m_options.source.durationSec);
  status(Tr(L"Preview your edits, then save a new copy."));
  invalidateLayout();
}
}  // namespace cr
