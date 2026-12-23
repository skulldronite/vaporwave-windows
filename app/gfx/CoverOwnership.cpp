// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/CoverOwnership.h"

#include <fstream>
#include <map>
#include <mutex>
#include <utility>

namespace cr::cover_detail {
namespace fs = std::filesystem;
namespace {
std::mutex& ClaimsMutex() {
  static std::mutex value;
  return value;
}
std::map<fs::path, uint8_t>& Pending() {
  static std::map<fs::path, uint8_t> value;
  return value;
}
using AliasKey = std::pair<fs::path, std::string>;
struct Alias {
  fs::path entry;
  uint8_t owners = 0;
};
std::map<AliasKey, Alias>& Aliases() {
  static std::map<AliasKey, Alias> value;
  return value;
}
std::map<fs::path, AliasKey>& AliasKeys() {
  static std::map<fs::path, AliasKey> value;
  return value;
}
fs::path Metadata(fs::path entry) {
  entry += L".owners";
  return entry;
}
uint8_t Take(const fs::path& entry) {
  std::scoped_lock const lock(ClaimsMutex());
  uint8_t aliasBits = 0;
  if (auto const key = AliasKeys().find(entry); key != AliasKeys().end()) {
    auto& alias = Aliases()[key->second];
    alias.entry = entry;  // The worker that actually stored pixels owns this memory key.
    aliasBits = alias.owners;
  }
  auto const found = Pending().find(entry);
  if (found == Pending().end()) return aliasBits;
  auto const bits = static_cast<uint8_t>(found->second | aliasBits);
  Pending().erase(found);
  return bits;
}
bool Write(const fs::path& entry, uint8_t bits) {
  std::ofstream out(Metadata(entry), std::ios::binary);
  out.put(static_cast<char>(bits));
  return out.good();
}
}  // namespace
uint8_t Owners(const fs::path& entry) {
  std::ifstream in(Metadata(entry), std::ios::binary);
  int const bits = in.get();
  // Existing caches have no ownership information: protect them as shared artwork.
  return bits > 0 && bits <= 31 ? static_cast<uint8_t>(bits) : uint8_t{1};
}
void Claim(const fs::path& entry, CoverUse use, const std::string& memoryKey) {
  std::scoped_lock const lock(ClaimsMutex());
  // Dropped thumbnail jobs need no unbounded bookkeeping; unknown entries stay protected.
  if (Pending().size() >= 65536 && !Pending().contains(entry)) Pending().erase(Pending().begin());
  auto const bit = static_cast<uint8_t>(1u << static_cast<unsigned>(use));
  Pending()[entry] |= bit;
  if (!memoryKey.empty()) {
    if (Aliases().size() >= 65536 || AliasKeys().size() >= 65536) {
      Aliases().clear();
      AliasKeys().clear();
    }
    AliasKey const key{entry.parent_path(), memoryKey};
    auto& alias = Aliases()[key];
    if (alias.entry.empty()) alias.entry = entry;
    alias.owners |= bit;
    AliasKeys()[entry] = key;
    Pending()[entry] |= alias.owners;
    Pending()[alias.entry] |= alias.owners;
  }
}
void Stamp(const fs::path& entry, bool fresh) {
  auto const added = Take(entry);
  uint8_t const old = fresh ? uint8_t{0} : Owners(entry);
  auto const bits = static_cast<uint8_t>(old | added);
  if (fresh || bits != old) Write(entry, bits == 0 ? uint8_t{1} : bits);
}
void Flush(const fs::path& dir) {
  std::map<fs::path, uint8_t> work;
  {
    std::scoped_lock const lock(ClaimsMutex());
    for (auto it = Pending().begin(); it != Pending().end();) {
      if (it->first.parent_path() != dir) {
        ++it;
        continue;
      }
      work.insert(*it);
      it = Pending().erase(it);
    }
  }
  for (auto const& [entry, bits] : work) {
    std::error_code error;
    if (!fs::is_regular_file(entry, error)) {
      // The decode may still be queued. Keep its claim until Store can stamp the new entry.
      std::scoped_lock const lock(ClaimsMutex());
      Pending()[entry] |= bits;
      continue;
    }
    auto const old = Owners(entry);
    if ((old | bits) != old) Write(entry, static_cast<uint8_t>(old | bits));
  }
}
void RemoveOwnerFile(const fs::path& entry) {
  std::error_code error;
  fs::remove(Metadata(entry), error);
}
bool ClearCategory(const fs::path& dir, CoverUse use) {
  if (use == CoverUse::Global) return false;
  Flush(dir);
  auto const bit = static_cast<uint8_t>(1u << static_cast<unsigned>(use));
  {
    std::scoped_lock const lock(ClaimsMutex());
    for (auto& [key, alias] : Aliases())
      if (key.first == dir)
        alias.owners = static_cast<uint8_t>(uint32_t{alias.owners} & ~uint32_t{bit});
    for (auto& [entry, bits] : Pending())
      if (entry.parent_path() == dir) bits = static_cast<uint8_t>(uint32_t{bits} & ~uint32_t{bit});
  }
  std::error_code error;
  if (!fs::exists(dir, error)) return !error;
  bool ok = true;
  for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
    std::error_code local;
    if (it->path().extension() != L".vwc" || it->is_symlink(local) || !it->is_regular_file(local))
      continue;
    uint8_t const owners = Owners(it->path());
    if ((owners & bit) == 0) continue;
    auto const remaining = static_cast<uint8_t>(uint32_t{owners} & ~uint32_t{bit});
    if (remaining != 0) {
      ok = Write(it->path(), remaining) && ok;
    } else {
      if (fs::remove(it->path(), local)) RemoveOwnerFile(it->path());
      if (local) ok = false;
    }
  }
  return ok && !error;
}
void Forget(const fs::path& dir) {
  std::scoped_lock const lock(ClaimsMutex());
  for (auto it = Aliases().begin(); it != Aliases().end();)
    if (it->first.first == dir)
      it = Aliases().erase(it);
    else
      ++it;
  for (auto it = AliasKeys().begin(); it != AliasKeys().end();)
    if (it->first.parent_path() == dir)
      it = AliasKeys().erase(it);
    else
      ++it;
  for (auto it = Pending().begin(); it != Pending().end();)
    if (it->first.parent_path() == dir)
      it = Pending().erase(it);
    else
      ++it;
}
}  // namespace cr::cover_detail
