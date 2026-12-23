// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Pictures (album covers) on their way to the screen: decoding runs on a few worker threads, the
// finished pixels are turned into a Direct2D bitmap on the UI thread, and bitmaps are kept in a
// bounded least-recently-used cache. The UI asks for a key; if the picture is not there yet the
// caller is told when it arrives.
#include "gfx/Gfx.h"
#include "gfx/Image.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace cr {

class ImageCache {
 public:
  ~ImageCache();
  ImageCache() = default;
  ImageCache(const ImageCache&) = delete;
  ImageCache& operator=(const ImageCache&) = delete;
  ImageCache(ImageCache&&) = delete;
  ImageCache& operator=(ImageCache&&) = delete;
  void init(Gfx* gfx, HWND notify, UINT wakeMessage, int workers = 2);
  void shutdown();
  void gfxChanged();  // the device was recreated: cached bitmaps are gone
  void clear();       // UI thread: discard cache and queued work, fence old completions

  // the bitmap for `key` if it is already there (also marks it as recently used)
  ComPtr<ID2D1Bitmap1> peek(const std::string& key);
  bool accent(const std::string& key,
              float rgb[3]);  // the picture's dominant colour, once it has been decoded
  // asks for `key`: `load` runs on a worker thread and returns the decoded pixels; `ready` runs on
  // the UI thread afterwards
  void request(const std::string& key, std::function<DecodedImage()> load,
               std::function<void()> ready);
  // UI thread, when the wake message arrives: turns finished decodes into bitmaps and calls the
  // `ready` callbacks
  void pump();

 private:
  struct Job {
    std::string key;
    std::function<DecodedImage()> load;
    uint64_t generation = 0;
  };
  struct Done {
    std::string key;
    DecodedImage img;
    uint64_t generation = 0;
  };
  void workerMain();

  Gfx* m_gfx = nullptr;
  HWND m_notify = nullptr;
  UINT m_wake = 0;
  std::mutex m_mtx;
  std::condition_variable m_cv;
  static constexpr size_t kMaxQueued = 96;  // waiting requests kept (more than any screen shows)
  std::deque<Job> m_jobs;                   // newest first: what is on screen now loads first
  std::deque<Done> m_done;
  std::vector<std::thread> m_workers;
  bool m_quit = false;
  uint64_t m_generation = 0;

  struct Entry {
    ComPtr<ID2D1Bitmap1> bmp;
    std::list<std::string>::iterator it{};
    float accent[3] = {-1, 0, 0};
    size_t bytes = 0;  // the bitmap's pixels (4 per pixel)
  };
  void evict();  // drops the least recently used pictures while over either limit
  std::unordered_map<std::string, Entry> m_cache;  // UI thread only
  std::list<std::string> m_lru;
  std::unordered_map<std::string, std::vector<std::function<void()>>> m_waiters;
  size_t m_cap = 700;                    // most pictures kept
  size_t m_byteCap = size_t{96} << 20U;  // most pixel memory kept (a few large covers add up)
  size_t m_bytes = 0;
};

}  // namespace cr
