#pragma once
#include <filesystem>
#include <string>

namespace vw {

// Per-user data directory (%APPDATA%\Vaporwave), created on first use.
std::filesystem::path AppDataDir();

// Appends a line to %APPDATA%\Vaporwave\vaporwave.log (truncated at every start). Thread safe.
void Log(const char* fmt, ...);

// Lets tests and the self-check mode redirect the log somewhere else (or to stdout when path is empty).
void SetLogFile(const std::filesystem::path& file);

}  // namespace vw
