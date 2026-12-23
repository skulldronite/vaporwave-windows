// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
#include "audio/AudioEngine.h"
#include "audio/ExportAudio.h"
#include "ui/ExportChoices.h"
#include "ui/ExportWaveform.h"
#include "ui/Panels.h"
#include "ui/PresetButton.h"
#include "ui/Reveal.h"
#include "ui/TextInput.h"
#include "ui/VolumeButton.h"

#include <future>
#include <mutex>

namespace cr {
class ExportDialog : public Widget {
 public:
  ExportDialog(const ExportDialog&) = delete;
  ExportDialog& operator=(const ExportDialog&) = delete;
  ExportDialog(ExportDialog&&) = delete;
  ExportDialog& operator=(ExportDialog&&) = delete;
  ExportDialog(vw::Track track, Widget* parent);
  ~ExportDialog() override;
  Size measure(Size avail) override;
  void arrange(Rect rect) override;
  void paint(Painter& painter) override;
  bool pointer(const PointerEvent& event) override;
  Widget* hitTest(Point local) override;
  bool captureKey(const KeyEvent& event) override;
  void popupClosed() override;
  void focusInitial();

 private:
  void build();
  void buildPreview(const std::shared_ptr<Stack>& content);
  void buildProcessing(const std::shared_ptr<Stack>& content);
  void chooseFormat(bool closing = false);
  void saveFormat(vw::ExportFormat format);
  void mp3ProtectionChoice();
  bool dirty() const;
  void dismiss();
  void preset(int index);
  void values(float speed, float pitch);
  void range(double start, double end, bool updateFields = true);
  void readRange(bool normalize = true);
  void preview();
  void startPreviewDevice();
  void preparePreview();
  void takePlayback();
  void returnPlayback();
  void previewMode(int mode);
  void leaveCopy();
  void playCopy();
  void updateCopy();
  bool prepareRange();
  void setTrim(bool on);
  void seek(double at);
  void save();
  void close();
  void poll();
  void complete();
  void status(const std::wstring& text);
  vw::ExportOptions m_options;
  Widget* m_parentDialog;
  std::shared_ptr<vw::AudioEngine> m_preview = std::make_shared<vw::AudioEngine>();
  std::future<bool> m_deviceJob;
  bool m_playWhenReady = false, m_pendingStart = false, m_handoff = false;
  bool m_pendingCopy = false, m_controlsMain = false;
  uint64_t m_returnRevision = 0;
  double m_handoffTarget = 0, m_handoffLead = .25;
  bool m_device = false, m_original = false, m_loop = false, m_linked = false;
  bool m_copyPlayback = false;
  bool m_busy = false, m_closed = false, m_closeAfter = false, m_deferred = false;
  std::shared_ptr<vw::ExportProgress> m_progress = std::make_shared<vw::ExportProgress>();
  std::atomic<bool> m_cancelWave{false};
  std::future<vw::ExportResult> m_job;
  std::future<vw::ExportEnvelope> m_waveJob;
  std::mutex m_waveMutex;
  vw::ExportEnvelope m_waveUpdate;
  std::filesystem::path m_savedPath;
  double m_savedDuration = 0, m_savedStart = 0;
  double m_trimStart = 0, m_trimEnd = 0;
  vw::ExportOptions m_exported;
  float m_savedSpeed = 1;
  bool m_trim = false, m_saved = false, m_saveAndClose = false;
  int m_reference = 2, m_selectedPreset = 2;
  float m_cleanSpeed = 1, m_cleanPitch = 1;
  double m_cleanStart = 0, m_cleanEnd = 0;
  std::shared_ptr<Stack> m_trimRow, m_processing, m_prompt;
  std::shared_ptr<Reveal> m_trimReveal, m_loopReveal, m_copyReveal;
  std::shared_ptr<VolumeButton> m_mute;
  float m_volume = .8f, m_restoreVolume = .8f;
  std::shared_ptr<Stack> m_content, m_editable, m_previewRow;
  std::shared_ptr<ExportWaveform> m_wave;
  std::shared_ptr<Label> m_title, m_status;
  std::shared_ptr<IconButton> m_close, m_play, m_link, m_save, m_show;
  std::shared_ptr<Button> m_cancel;
  std::shared_ptr<PresetButton> m_playCopy;
  AnimatedFloat m_cancelPresence{0}, m_showPresence{0};
  std::shared_ptr<ExportChoices> m_compare;
  std::shared_ptr<SliderRow> m_speed, m_pitch;
  std::shared_ptr<TextInput> m_start, m_end;
  std::vector<std::shared_ptr<PresetButton>> m_presets;
};
}  // namespace cr
