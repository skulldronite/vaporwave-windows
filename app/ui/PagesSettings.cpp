#include "ui/SettingsInternal.h"

namespace cr {
std::shared_ptr<Page> MakeSettingsPage() {
    return std::make_shared<settings_detail::SettingsPage>();
}
}  // namespace cr
