#pragma once
// Pictures (album covers) on their way to the screen: decoding runs on a few worker threads, the finished pixels are
// turned into a Direct2D bitmap on the UI thread, and bitmaps are kept in a bounded least-recently-used cache. The UI
// asks for a key; if the picture is not there yet the caller is told when it arrives.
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
    void init(Gfx* gfx, HWND notify, UINT wakeMessage, int workers = 3);
    void shutdown();
    void gfxChanged();  // the device was recreated: cached bitmaps are gone

    // the bitmap for `key` if it is already there (also marks it as recently used)
    ComPtr<ID2D1Bitmap1> peek(const std::string& key);
    bool accent(const std::string& key, float rgb[3]);  // the picture's dominant colour, once it has been decoded
    // asks for `key`: `load` runs on a worker thread and returns the decoded pixels; `ready` runs on the UI thread
    // afterwards
    void request(const std::string& key, std::function<DecodedImage()> load, std::function<void()> ready);
    // UI thread, when the wake message arrives: turns finished decodes into bitmaps and calls the `ready` callbacks
    void pump();

private:
    struct Job {
        std::string key;
        std::function<DecodedImage()> load;
    };
    struct Done {
        std::string key;
        DecodedImage img;
    };
    void workerMain();

    Gfx* m_gfx = nullptr;
    HWND m_notify = nullptr;
    UINT m_wake = 0;
    std::mutex m_mtx;
    std::condition_variable m_cv;
    std::deque<Job> m_jobs;  // newest first: what is on screen now loads first
    std::vector<Done> m_done;
    std::vector<std::thread> m_workers;
    bool m_quit = false;

    struct Entry {
        ComPtr<ID2D1Bitmap1> bmp;
        std::list<std::string>::iterator it;
        float accent[3] = {-1, 0, 0};
    };
    std::unordered_map<std::string, Entry> m_cache;  // UI thread only
    std::list<std::string> m_lru;
    std::unordered_map<std::string, std::vector<std::function<void()>>> m_waiters;
    size_t m_cap = 700;
};

}  // namespace cr
