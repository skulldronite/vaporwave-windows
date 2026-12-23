// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "library/UserData.h"
#include "library/VisualizerJson.h"

namespace vw::tests {
void VisualizerPersistenceChecks() {
  WriteText(TestPath("state.json"), "{}");
  UserData user;
  auto& p = user.settings.visualizer;
  Check(!p.enabled && !p.hasPrevious, "tuning is hidden and has no initial snapshot");
  CloseVisualizerSession(p);
  Check(!p.hasPrevious, "opening and closing without edits creates no snapshot");
  p.enabled = true;
  p.selected = VisualizerProfile::Alternative;
  p.profiles[0].views[0].flutter = 32;
  p.profiles[0].views[1].fullness = 47;
  p.profiles[0].bars = 1.2f;
  p.profiles[1].views[0].height = 155;
  p.profiles[1].views[1].fall = 222;
  p.profiles[1].bars = 1.8f;
  p.edited = true;
  user.save();
  UserData live;
  live.load();
  Check(live.settings.visualizer.profiles == p.profiles &&
            live.settings.visualizer.selected == p.selected && live.settings.visualizer.enabled &&
            !live.settings.visualizer.hasPrevious,
        "autosave preserves both profiles and views without creating a closure snapshot");
  CloseVisualizerSession(p);
  auto const snapshot = p.previous;
  user.save();
  UserData next;
  next.load();
  auto& n = next.settings.visualizer;
  Check(n.hasPrevious && n.previous == snapshot, "closure snapshot survives restart");
  n.profiles[1].views[0].height = 120;
  n.profiles[0].bars = 2;
  next.save();
  UserData again;
  again.load();
  Check(again.settings.visualizer.previous == snapshot &&
            again.settings.visualizer.profiles == n.profiles,
        "live edits persist while last closed preferences remain frozen");
  CloseVisualizerSession(n);
  Check(n.previous == n.profiles, "next clean closure advances the snapshot");
  VisualizerPreferences malformed;
  LoadVisualizer(nlohmann::json::parse(R"({"previous":[null,null],
      "profiles":[{"bars":9,"views":[{"rise":999,"width":99},{}]}]})"),
                 malformed);
  Check(!malformed.hasPrevious, "invalid snapshot is unavailable");
  Near(malformed.profiles[0].bars, 4, 1e-5);
  Near(malformed.profiles[0].views[0].rise, 250, 1e-5);
  Near(malformed.profiles[0].views[0].width, 8, 1e-5);
  Near(malformed.profiles[0].views[1].fullness, 40, 1e-5);
}
}  // namespace vw::tests
