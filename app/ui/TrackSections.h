#pragma once
#include "ui/Scroll.h"

namespace cr {
// One scroll content tree, with independently virtualized leading sections and song rows.
std::shared_ptr<Widget> MakeTrackSections(std::shared_ptr<Widget> leading,
                                          std::shared_ptr<VirtualItems> tracks);
}  // namespace cr
