#pragma once
#include "ui/Widget.h"
namespace cr {
std::shared_ptr<Widget> MakeExportProgressStrip();
void TickBackgroundExports();
}
