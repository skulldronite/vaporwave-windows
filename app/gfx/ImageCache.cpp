// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "gfx/ImageCache.h"
#include "gfx/CoverMetrics.h"
#include "util/Log.h"

#include <objbase.h>

#include <algorithm>
#include <chrono>

namespace cr {

ImageCache::~ImageCache() {
  shutdown();
}

void ImageCache::init(Gfx* gfx, HWND notify, UINT wakeMessage, int workers) {
  m_gfx = gfx;
  m_notify = notify;
  m_wake = wakeMessage;
  for (int i = 0; i < workers; ++i)
    m_workers.emplace_back([this] { workerMain(); });
}

void ImageCache::shutdown() {
  {
    std::scoped_lock const lock(m_mtx);
    m_quit = true;
  }
  m_cv.notify_all();
  for (auto& t : m_workers)
    if (t.joinable()) t.join();
  m_workers.clear();
}

void ImageCache::gfxChanged() {
  m_cache.clear();
  m_lru.clear();
  m_bytes = 0;
}

void ImageCache::clear() {
  gfxChanged();
  m_waiters.clear();
  std::scoped_lock const lock(m_mtx);
  ++m_generation;
  m_jobs.clear();
  m_done.clear();
}

void ImageCache::evict() {
  // never drop the picture just added (it is at the front), however large it is
  while (m_lru.size() > 1 && (m_cache.size() > m_cap || m_bytes > m_byteCap)) {
    auto const it = m_cache.find(m_lru.back());
    if (it != m_cache.end()) {
      m_bytes -= std::min(m_bytes, it->second.bytes);
      m_cache.erase(it);
    }
    m_lru.pop_back();
  }
}

void ImageCache::workerMain() {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  // Pictures are never urgent next to drawing and input: on a busy machine the UI thread wins.
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
  for (;;) {
    Job job;
    {
      std::unique_lock<std::mutex> lock(m_mtx);
      m_cv.wait(lock, [this] { return m_quit || !m_jobs.empty(); });
      if (m_quit) break;
      job = std::move(m_jobs.front());
      m_jobs.pop_front();
    }
    DecodedImage img;
    try {
      img = job.load();
    } catch (const std::exception& error) {  // e.g. out of memory: no picture, not the end
      vw::Log("cover could not be loaded: {}", error.what());
    }
    {
      std::scoped_lock const lock(m_mtx);
      if (job.generation != m_generation) continue;
      m_done.push_back(Done{.key = std::move(job.key), .img = std::move(img),
                            .generation = job.generation});
    }
    if (m_notify != nullptr) PostMessageW(m_notify, m_wake, 0, 0);
  }
  CoUninitialize();
}

ComPtr<ID2D1Bitmap1> ImageCache::peek(const std::string& key) {
  auto const it = m_cache.find(key);
  if (it == m_cache.end()) return nullptr;
  CountCover(CoverEvent::MemoryHit, key);
  m_lru.splice(m_lru.begin(), m_lru, it->second.it);  // most recently used, without copying the key
  return it->second.bmp;
}

bool ImageCache::accent(const std::string& key, float rgb[3]) {
  auto const it = m_cache.find(key);
  if (it == m_cache.end() || it->second.accent[0] < 0) return false;
  for (int k = 0; k < 3; ++k)
    rgb[k] = it->second.accent[k];
  return true;
}

void ImageCache::request(const std::string& key, std::function<DecodedImage()> load,
                         std::function<void()> ready) {
  if (m_cache.contains(key)) {
    CountCover(CoverEvent::MemoryHit, key);
    if (ready) ready();
    return;
  }
  auto& w = m_waiters[key];
  bool const first = w.empty();
  if (ready)
    w.push_back(std::move(ready));
  else if (first)
    w.emplace_back([] {});
  {
    std::scoped_lock const lock(m_mtx);
    if (!first) {  // already queued or being decoded: asked for again, so it is wanted now
      CountCover(CoverEvent::Joined, key);
      auto const queued = std::find_if(m_jobs.begin(), m_jobs.end(),
                                       [&key](const Job& j) { return j.key == key; });
      if (queued != m_jobs.end() && queued != m_jobs.begin()) {
        Job moved = std::move(*queued);
        m_jobs.erase(queued);
        m_jobs.push_front(std::move(moved));
      }
      return;
    }
    m_jobs.push_front(
        Job{.key = key, .load = std::move(load), .generation = m_generation});
    // A fast scroll asks for far more pictures than can be decoded in time, and most of those rows
    // are gone before their turn. Only the newest requests are kept; a dropped one is simply asked
    // for again if its row shows up again.
    while (m_jobs.size() > kMaxQueued) {
      m_waiters.erase(m_jobs.back().key);
      m_jobs.pop_back();
    }
  }
  m_cv.notify_one();
}

void ImageCache::pump() {
  // turning pixels into bitmaps costs the UI thread; do at most ~2 ms of it per call so a burst of
  // finished pictures (fast scrolling) never freezes a frame, and ask to be called again for the
  // rest
  auto const start = std::chrono::steady_clock::now();
  for (;;) {
    Done d;
    {
      std::scoped_lock const lock(m_mtx);
      if (m_done.empty()) return;
      d = std::move(m_done.front());
      m_done.pop_front();
    }
    if (d.img.ok()) {
      ComPtr<ID2D1Bitmap1> const bmp = MakeBitmap(*m_gfx, d.img);
      if (bmp != nullptr) {
        if (auto const old = m_cache.find(d.key); old != m_cache.end()) {  // decoded twice
          m_bytes -= std::min(m_bytes, old->second.bytes);
          m_lru.erase(old->second.it);
          m_cache.erase(old);
        }
        m_lru.push_front(d.key);
        Entry en{.bmp = bmp, .it = m_lru.begin()};
        for (int k = 0; k < 3; ++k)
          en.accent[k] = d.img.accent[k];
        en.bytes = size_t{d.img.width} * d.img.height * 4;
        m_bytes += en.bytes;
        m_cache[d.key] = std::move(en);
        evict();
      }
    }
    auto const w = m_waiters.find(d.key);
    if (w != m_waiters.end()) {
      auto const cbs = std::move(w->second);
      m_waiters.erase(w);
      for (auto const& cb : cbs)
        cb();
    }
    if (std::chrono::steady_clock::now() - start > std::chrono::microseconds(2000)) {
      bool more = false;
      {
        std::scoped_lock const lock(m_mtx);
        more = !m_done.empty();
      }
      if (more && (m_notify != nullptr)) PostMessageW(m_notify, m_wake, 0, 0);
      return;
    }
  }
}

}  // namespace cr
