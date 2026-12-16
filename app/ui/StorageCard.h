#pragma once
#include "ui/Panels.h"

namespace cr {
std::shared_ptr<Panel> MakeStorageCard();
void TickStorageCard(Panel& card);
}  // namespace cr

