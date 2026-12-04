#pragma once

#include <string>
#include <vector>

namespace vw {

// Parses the process command line with Windows quoting rules. The returned strings own their
// storage.
[[nodiscard]] std::vector<std::wstring> CommandLineArgs();

}  // namespace vw
