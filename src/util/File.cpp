#include "util/File.h"

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

namespace vw {

void FileCloser::operator()(std::FILE* file) const noexcept {
    if (file != nullptr) static_cast<void>(std::fclose(file));
}

OpenedFile OpenFile(const std::filesystem::path& path, const wchar_t* mode) {
    std::FILE* file = nullptr;
    const errno_t error = _wfopen_s(&file, path.c_str(), mode);
    if (error != 0 || file == nullptr) return OpenedFile{UniqueFile{}, error != 0 ? error : EINVAL};
    return OpenedFile{UniqueFile{file}, 0};
}

std::string ErrnoMessage(int error) {
    std::array<char, 256> text{};
    if (strerror_s(text.data(), text.size(), error) != 0) return "error " + std::to_string(error);
    return std::string{text.data()};
}

}  // namespace vw
