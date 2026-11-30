#pragma once
#include <sal.h>

#include <filesystem>

namespace vw {

// Per-user data directory (%APPDATA%\Vaporwave), created on first use.
std::filesystem::path AppDataDir();

// Appends a printf-formatted line to %APPDATA%\Vaporwave\vaporwave.log (truncated at every start). Thread safe.
// The format string is checked against the arguments: by clang (clang-tidy) through the format attribute and by
// MSVC's code analysis through the SAL annotation.
#if defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
void Log(_In_z_ _Printf_format_string_ const char* fmt, ...);

// Lets tests and the self-check mode redirect the log somewhere else (or to stdout when path is empty).
void SetLogFile(const std::filesystem::path& file);

}  // namespace vw
