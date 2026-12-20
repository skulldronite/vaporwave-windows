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
std::mutex claimsMutex;
std::map<fs::path, uint8_t> pending;
using AliasKey = std::pair<fs::path, std::string>;
struct Alias { fs::path entry; uint8_t owners = 0; };
std::map<AliasKey, Alias> aliases;
std::map<fs::path, AliasKey> aliasKeys;
fs::path Metadata(fs::path entry) { entry += L".owners"; return entry; }
uint8_t Take(const fs::path& entry) {
  std::scoped_lock const lock(claimsMutex);
  uint8_t aliasBits = 0;
  if (auto const key = aliasKeys.find(entry); key != aliasKeys.end()) {
    auto& alias = aliases[key->second];
    alias.entry = entry;  // The worker that actually stored pixels owns this memory key.
    aliasBits = alias.owners;
  }
  auto const found = pending.find(entry);
  if (found == pending.end()) return aliasBits;
  auto const bits = static_cast<uint8_t>(found->second | aliasBits);
  pending.erase(found);
  return bits;
}
bool Write(const fs::path& entry, uint8_t bits) {
  std::ofstream out(Metadata(entry), std::ios::binary | std::ios::trunc);
  out.put(static_cast<char>(bits));
  return out.good();
}
}
uint8_t Owners(const fs::path& entry) {
  std::ifstream in(Metadata(entry), std::ios::binary);
  int const bits = in.get();
  // Existing caches have no ownership information: protect them as shared artwork.
  return bits > 0 && bits <= 31 ? static_cast<uint8_t>(bits) : uint8_t{1};
}
void Claim(const fs::path& entry, CoverUse use, const std::string& memoryKey) {
  std::scoped_lock const lock(claimsMutex);
  // Dropped thumbnail jobs need no unbounded bookkeeping; unknown entries stay protected.
  if (pending.size() >= 65536 && !pending.contains(entry)) pending.erase(pending.begin());
  uint8_t const bit = static_cast<uint8_t>(1u << static_cast<unsigned>(use));
  pending[entry] |= bit;
  if (!memoryKey.empty()) {
    if (aliases.size() >= 65536 || aliasKeys.size() >= 65536) {
      aliases.clear();
      aliasKeys.clear();
    }
    AliasKey const key{entry.parent_path(), memoryKey};
    auto& alias = aliases[key];
    if (alias.entry.empty()) alias.entry = entry;
    alias.owners |= bit;
    aliasKeys[entry] = key;
    pending[entry] |= alias.owners;
    pending[alias.entry] |= alias.owners;
  }
}
void Stamp(const fs::path& entry, bool fresh) {
  auto const added = Take(entry);
  uint8_t const old = fresh ? uint8_t{0} : Owners(entry);
  uint8_t const bits = static_cast<uint8_t>(old | added);
  if (fresh || bits != old) Write(entry, bits == 0 ? uint8_t{1} : bits);
}
void Flush(const fs::path& dir) {
  std::map<fs::path, uint8_t> work;
  {
    std::scoped_lock const lock(claimsMutex);
    for (auto it = pending.begin(); it != pending.end();) {
      if (it->first.parent_path() != dir) { ++it; continue; }
      work.insert(*it);
      it = pending.erase(it);
    }
  }
  for (auto const& [entry, bits] : work) {
    std::error_code error;
    if (!fs::is_regular_file(entry, error)) {
      // The decode may still be queued. Keep its claim until Store can stamp the new entry.
      std::scoped_lock const lock(claimsMutex);
      pending[entry] |= bits;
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
  uint8_t const bit = static_cast<uint8_t>(1u << static_cast<unsigned>(use));
  {
    std::scoped_lock const lock(claimsMutex);
    for (auto& [key, alias] : aliases)
      if (key.first == dir) alias.owners = static_cast<uint8_t>(alias.owners & ~bit);
    for (auto& [entry, bits] : pending)
      if (entry.parent_path() == dir) bits = static_cast<uint8_t>(bits & ~bit);
  }
  std::error_code error;
  if (!fs::exists(dir, error)) return !error;
  bool ok = true;
  for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
    std::error_code local;
    if (it->path().extension() != L".vwc" || it->is_symlink(local) ||
        !it->is_regular_file(local)) continue;
    uint8_t const owners = Owners(it->path());
    if ((owners & bit) == 0) continue;
    uint8_t const remaining = static_cast<uint8_t>(owners & ~bit);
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
  std::scoped_lock const lock(claimsMutex);
  for (auto it = aliases.begin(); it != aliases.end();)
    if (it->first.first == dir) it = aliases.erase(it);
    else ++it;
  for (auto it = aliasKeys.begin(); it != aliasKeys.end();)
    if (it->first.parent_path() == dir) it = aliasKeys.erase(it);
    else ++it;
  for (auto it = pending.begin(); it != pending.end();)
    if (it->first.parent_path() == dir) it = pending.erase(it);
    else ++it;
}
}  // namespace cr::cover_detail
