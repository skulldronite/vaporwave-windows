#include "gfx/ImageCache.h"

#include <objbase.h>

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
        std::lock_guard<std::mutex> lock(m_mtx);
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
}

void ImageCache::workerMain() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(m_mtx);
            m_cv.wait(lock, [this] { return m_quit || !m_jobs.empty(); });
            if (m_quit) break;
            job = std::move(m_jobs.front());
            m_jobs.pop_front();
        }
        DecodedImage img = job.load();
        {
            std::lock_guard<std::mutex> lock(m_mtx);
            m_done.push_back(Done{std::move(job.key), std::move(img)});
        }
        if (m_notify) PostMessageW(m_notify, m_wake, 0, 0);
    }
    CoUninitialize();
}

ComPtr<ID2D1Bitmap1> ImageCache::peek(const std::string& key) {
    auto it = m_cache.find(key);
    if (it == m_cache.end()) return nullptr;
    m_lru.erase(it->second.it);
    m_lru.push_front(key);
    it->second.it = m_lru.begin();
    return it->second.bmp;
}

bool ImageCache::accent(const std::string& key, float rgb[3]) {
    auto it = m_cache.find(key);
    if (it == m_cache.end() || it->second.accent[0] < 0) return false;
    for (int k = 0; k < 3; ++k)
        rgb[k] = it->second.accent[k];
    return true;
}

void ImageCache::request(const std::string& key, std::function<DecodedImage()> load, std::function<void()> ready) {
    if (m_cache.count(key)) {
        if (ready) ready();
        return;
    }
    auto& w = m_waiters[key];
    bool first = w.empty();
    if (ready)
        w.push_back(std::move(ready));
    else if (first)
        w.push_back([] {});
    if (!first) return;  // already being decoded
    {
        std::lock_guard<std::mutex> lock(m_mtx);
        m_jobs.push_front(Job{key, std::move(load)});  // the most recent request goes first
    }
    m_cv.notify_one();
}

void ImageCache::pump() {
    // turning pixels into bitmaps costs the UI thread; do at most ~2 ms of it per call so a burst of finished pictures
    // (fast scrolling) never freezes a frame, and ask to be called again for the rest
    auto start = std::chrono::steady_clock::now();
    for (;;) {
        Done d;
        {
            std::lock_guard<std::mutex> lock(m_mtx);
            if (m_done.empty()) return;
            d = std::move(m_done.front());
            m_done.erase(m_done.begin());
        }
        if (d.img.ok()) {
            ComPtr<ID2D1Bitmap1> bmp = MakeBitmap(*m_gfx, d.img);
            if (bmp) {
                m_lru.push_front(d.key);
                Entry en{bmp, m_lru.begin()};
                for (int k = 0; k < 3; ++k)
                    en.accent[k] = d.img.accent[k];
                m_cache[d.key] = en;
                while (m_cache.size() > m_cap) {
                    m_cache.erase(m_lru.back());
                    m_lru.pop_back();
                }
            }
        }
        auto w = m_waiters.find(d.key);
        if (w != m_waiters.end()) {
            auto cbs = std::move(w->second);
            m_waiters.erase(w);
            for (auto& cb : cbs)
                cb();
        }
        if (std::chrono::steady_clock::now() - start > std::chrono::microseconds(2000)) {
            bool more;
            {
                std::lock_guard<std::mutex> lock(m_mtx);
                more = !m_done.empty();
            }
            if (more && m_notify) PostMessageW(m_notify, m_wake, 0, 0);
            return;
        }
    }
}

}  // namespace cr
