#include "platform/Smtc.h"

#include "util/Log.h"
#include "util/Text.h"

#include <systemmediatransportcontrolsinterop.h>
#include <unknwn.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/base.h>

namespace vw {

using namespace winrt::Windows::Media;
using namespace winrt::Windows::Storage::Streams;

struct Smtc::Impl {
    SystemMediaTransportControls controls{nullptr};
    winrt::event_token buttonToken{};
};

Smtc::Smtc() = default;
Smtc::~Smtc() {
    shutdown();
}

bool Smtc::init(HWND hwnd) {
    m_impl = std::make_unique<Impl>();
    m_quit = false;
    m_thread = std::thread([this, hwnd] { threadMain(hwnd); });
    return true;
}

void Smtc::shutdown() {
    if (!m_thread.joinable()) return;
    m_quit = true;
    m_cv.notify_all();
    m_thread.join();
    m_impl.reset();
}

void Smtc::setTrack(const Track& t, std::vector<uint8_t> cover) {
    Job j;
    j.kind = Job::Track;
    j.track = t;
    j.cover = std::move(cover);
    {
        std::scoped_lock const lk(m_mutex);
        m_jobs.push_back(std::move(j));
    }
    m_cv.notify_one();
}

void Smtc::clearTrack() {
    Job j;
    j.kind = Job::Clear;
    {
        std::scoped_lock const lk(m_mutex);
        m_jobs.push_back(std::move(j));
    }
    m_cv.notify_one();
}

void Smtc::setPlaying(bool playing) {
    Job j;
    j.kind = Job::Status;
    j.playing = playing;
    {
        std::scoped_lock const lk(m_mutex);
        m_jobs.push_back(std::move(j));
    }
    m_cv.notify_one();
}

MediaCommand Smtc::poll() {
    return static_cast<MediaCommand>(m_command.exchange(0));
}

void Smtc::threadMain(HWND hwnd) {
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        auto const interop =
            winrt::get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
        winrt::check_hresult(interop->GetForWindow(hwnd, winrt::guid_of<SystemMediaTransportControls>(),
                                                   winrt::put_abi(m_impl->controls)));
        auto const& c = m_impl->controls;
        c.IsEnabled(true);
        c.IsPlayEnabled(true);
        c.IsPauseEnabled(true);
        c.IsStopEnabled(true);
        c.IsNextEnabled(true);
        c.IsPreviousEnabled(true);
        c.PlaybackStatus(MediaPlaybackStatus::Closed);
        m_impl->buttonToken = c.ButtonPressed(
            [this](SystemMediaTransportControls const&, SystemMediaTransportControlsButtonPressedEventArgs const& a) {
                MediaCommand cmd = MediaCommand::None;
                switch (a.Button()) {
                case SystemMediaTransportControlsButton::Play:
                    cmd = MediaCommand::Play;
                    break;
                case SystemMediaTransportControlsButton::Pause:
                    cmd = MediaCommand::Pause;
                    break;
                case SystemMediaTransportControlsButton::Stop:
                    cmd = MediaCommand::Stop;
                    break;
                case SystemMediaTransportControlsButton::Next:
                    cmd = MediaCommand::Next;
                    break;
                case SystemMediaTransportControlsButton::Previous:
                    cmd = MediaCommand::Prev;
                    break;
                default:
                    break;
                }
                if (cmd != MediaCommand::None) m_command = static_cast<int>(cmd);
            });
        Log("media transport controls ready");
    } catch (winrt::hresult_error const& e) {
        Log("media transport controls unavailable: {}", Narrow(e.message().c_str()));
        return;
    }

    auto const& c = m_impl->controls;
    for (;;) {
        std::vector<Job> jobs;
        {
            std::unique_lock<std::mutex> lk(m_mutex);
            m_cv.wait(lk, [&] { return m_quit.load() || !m_jobs.empty(); });
            if (m_quit) break;
            jobs.swap(m_jobs);
        }
        for (Job& j : jobs) {
            try {
                if (j.kind == Job::Track) {
                    auto const up = c.DisplayUpdater();
                    up.Type(MediaPlaybackType::Music);
                    up.MusicProperties().Title(winrt::to_hstring(j.track.title));
                    up.MusicProperties().Artist(winrt::to_hstring(j.track.artist));
                    up.MusicProperties().AlbumTitle(winrt::to_hstring(j.track.album));
                    if (!j.cover.empty()) {
                        InMemoryRandomAccessStream const stream;
                        DataWriter const writer(stream);
                        writer.WriteBytes(
                            winrt::array_view<const uint8_t>(j.cover.data(), j.cover.data() + j.cover.size()));
                        writer.StoreAsync().get();
                        writer.DetachStream();
                        up.Thumbnail(RandomAccessStreamReference::CreateFromStream(stream));
                    } else {
                        up.Thumbnail(nullptr);
                    }
                    up.Update();
                } else if (j.kind == Job::Clear) {
                    c.DisplayUpdater().ClearAll();
                    c.PlaybackStatus(MediaPlaybackStatus::Closed);
                } else if (j.kind == Job::Status) {
                    c.PlaybackStatus(j.playing ? MediaPlaybackStatus::Playing : MediaPlaybackStatus::Paused);
                }
            } catch (winrt::hresult_error const& e) {
                Log("media transport controls update failed: {}", Narrow(e.message().c_str()));
            }
        }
    }
    try {
        c.ButtonPressed(m_impl->buttonToken);
        c.IsEnabled(false);
    } catch (const winrt::hresult_error& e) {
        Log("media transport controls shutdown failed: {}", Narrow(e.message().c_str()));
    }
    winrt::uninit_apartment();
}

}  // namespace vw
