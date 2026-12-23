// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/CoverDiskCache.h"

#include "gfx/Accent.h"
#include "gfx/CoverOwnership.h"
#include "util/I18n.h"
#include "util/Log.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <mutex>
#include <system_error>
#include <vector>

namespace cr {

namespace fs = std::filesystem;

namespace {

constexpr char kMagic[4] = {'V', 'W', 'C', '4'};
constexpr size_t kHeader = 4 + 4 + 4 + 12;  // magic, width, height, accent (3 floats)
constexpr UINT kMaxSide = 512;              // anything larger is not ours
std::atomic<uint64_t>& ByteLimit() {
  static std::atomic<uint64_t> value{0};
  return value;
}
std::atomic<uint64_t>& Generation() {
  static std::atomic<uint64_t> value{0};
  return value;
}
std::mutex& StoreMutex() {
  static std::mutex value;
  return value;
}

uint64_t Fnv1a(const std::string& s) {
  uint64_t h = 1469598103934665603ULL;
  for (unsigned char const c : s) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  return h;
}

fs::path EntryPath(const fs::path& dir, const std::string& signature) {
  return dir / std::format("{:016x}.vwc", Fnv1a(signature));
}

// Deletes the oldest entries until the folder is back under its limit.
void Trim(const fs::path& dir) {
  uint64_t const limit = ByteLimit().load();
  if (limit == 0) return;
  struct Item {
    fs::path path;
    uintmax_t size = 0;
    fs::file_time_type when;
  };
  std::vector<Item> items;
  uintmax_t total = 0;
  std::error_code ec;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->path().extension() != L".vwc") continue;
    std::error_code e1, e2;
    uintmax_t const size = it->file_size(e1);
    auto const when = it->last_write_time(e2);
    if (e1 || e2) continue;
    items.push_back({.path = it->path(), .size = size, .when = when});
    total += size;
  }
  if (total <= limit) return;
  std::ranges::sort(items, {}, &Item::when);
  for (auto const& item : items) {
    if (total <= limit - limit / 4) break;
    std::error_code rm;
    if (fs::remove(item.path, rm)) {
      total -= std::min(total, item.size);
      cover_detail::RemoveOwnerFile(item.path);
    }
  }
}

}  // namespace

std::string CoverSignature(const std::string& path, uint64_t offset, uint32_t size, int64_t mtime,
                           int px) {
  return path + '|' + std::to_string(offset) + '|' + std::to_string(size) + '|' +
         std::to_string(mtime) + '|' + std::to_string(px);
}

fs::path CoverDiskDir() {
  return vw::AppDataDir() / L"cover-cache";
}

bool CoverDiskLoad(const fs::path& dir, const std::string& signature, DecodedImage& out) {
  std::ifstream in(EntryPath(dir, signature), std::ios::binary);
  if (!in) return false;
  uint8_t head[kHeader];
  if (!in.read(reinterpret_cast<char*>(head), kHeader) ||
      (std::memcmp(head, kMagic, 4) != 0 && std::memcmp(head, "VWC3", 4) != 0))
    return false;
  uint32_t w = 0, h = 0;
  std::memcpy(&w, head + 4, 4);
  std::memcpy(&h, head + 8, 4);
  if (w == 0 || h == 0 || w > kMaxSide || h > kMaxSide) return false;
  DecodedImage img;
  img.width = w;
  img.height = h;
  std::memcpy(img.accent, head + 12, sizeof img.accent);
  size_t const bytes = size_t{w} * h * 4;
  img.bgra.resize(bytes);
  if (!in.read(reinterpret_cast<char*>(img.bgra.data()), static_cast<std::streamsize>(bytes)))
    return false;
  if (in.peek() != std::ifstream::traits_type::eof()) return false;  // longer than it says
  // Upgrade legacy colour metadata from cached pixels; never reread the music/artwork source.
  if (head[3] == '3') ComputeAccent(img.bgra, img.accent, img.width);
  out = std::move(img);
  CoverDiskFlushClaims(dir);
  return true;
}

void CoverDiskStore(const fs::path& dir, const std::string& signature, const DecodedImage& img,
                    uint64_t ticket) {
  if (!img.ok() || img.width > kMaxSide || img.height > kMaxSide ||
      img.bgra.size() != size_t{img.width} * img.height * 4)
    return;
  // Serialize stores and trimming; recheck the budget during long sessions as well as at startup.
  static fs::path trimmedDir;
  static uintmax_t writtenSinceTrim = 0;
  static uint64_t lastLimit = UINT64_MAX;
  std::scoped_lock const lock(StoreMutex());
  if (ticket != UINT64_MAX && ticket != Generation().load()) return;
  std::error_code ec;
  fs::create_directories(dir, ec);
  if (trimmedDir != dir || lastLimit != ByteLimit().load()) {
    Trim(dir);
    trimmedDir = dir;
    writtenSinceTrim = 0;
    lastLimit = ByteLimit().load();
  }
  fs::path const target = EntryPath(dir, signature);
  bool const fresh = !fs::exists(target, ec);
  fs::path tmp = target;
  tmp += L"." + std::to_wstring(GetCurrentThreadId()) + L".tmp";
  {
    std::ofstream out(tmp, std::ios::binary);
    if (!out) return;
    uint8_t head[kHeader];
    std::memcpy(head, kMagic, 4);
    std::memcpy(head + 4, &img.width, 4);
    std::memcpy(head + 8, &img.height, 4);
    std::memcpy(head + 12, img.accent, sizeof img.accent);
    out.write(reinterpret_cast<const char*>(head), kHeader);
    out.write(reinterpret_cast<const char*>(img.bgra.data()),
              static_cast<std::streamsize>(img.bgra.size()));
    if (!out.good()) {
      out.close();
      fs::remove(tmp, ec);
      return;
    }
  }
  fs::rename(tmp, target, ec);  // replaces an existing entry
  if (ec) {
    fs::remove(tmp, ec);
    return;
  }
  cover_detail::Stamp(target, fresh);
  writtenSinceTrim += kHeader + img.bgra.size();
  if (writtenSinceTrim >= uintmax_t{1} << 20U) {
    Trim(dir);
    writtenSinceTrim = 0;
  }
}

void CoverDiskSetLimit(uint64_t bytes) {
  ByteLimit() = bytes;
}
uint64_t CoverDiskGeneration() {
  return Generation().load();
}
void CoverDiskClaim(const fs::path& dir, const std::string& signature, CoverUse use,
                    const std::string& memoryKey) {
  cover_detail::Claim(EntryPath(dir, signature), use, memoryKey);
}
void CoverDiskFlushClaims(const fs::path& dir) {
  std::scoped_lock const lock(StoreMutex());
  cover_detail::Flush(dir);
}
bool CoverDiskClearCategory(const fs::path& dir, CoverUse use) {
  if (use == CoverUse::Global) return false;
  std::scoped_lock const lock(StoreMutex());
  ++Generation();
  return cover_detail::ClearCategory(dir, use);
}
void CoverDiskTrim(const fs::path& dir) {
  std::scoped_lock const lock(StoreMutex());
  Trim(dir);
}
bool CoverDiskClear(const fs::path& dir) {
  std::scoped_lock const lock(StoreMutex());
  ++Generation();
  cover_detail::Forget(dir);
  std::error_code ec;
  if (!fs::exists(dir, ec)) return !ec;
  bool ok = true;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    auto const ext = it->path().extension();
    if (ext != L".vwc" && ext != L".tmp" && ext != L".owners") continue;
    std::error_code error;
    if (!it->is_regular_file(error) || it->is_symlink(error)) continue;
    fs::remove(it->path(), error);
    if (error) ok = false;
  }
  return ok && !ec;
}

}  // namespace cr
