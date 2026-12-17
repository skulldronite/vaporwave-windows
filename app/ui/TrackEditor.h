#pragma once
#include "library/Track.h"
#include <functional>
namespace cr {
class Widget;
void ShowTrackEditor(const vw::Track& track, Widget* parent = nullptr,
                     std::function<void(const vw::Track&)> saved = {});
}
