#include "platform/Smtc.h"

#include "util/Log.h"
#include "util/Text.h"

#include <systemmediatransportcontrolsinterop.h>
#include <windows.storage.streams.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/base.h>

#include <algorithm>
#include <chrono>
#include <thread>

namespace vw {

using namespace winrt::Windows::Media;
using namespace winrt::Windows::Storage::Streams;

namespace {

class RuntimeApartment {
public:
    RuntimeApartment() { winrt::init_apartment(winrt::apartment_type::multi_threaded); }
    ~RuntimeApartment() { winrt::uninit_apartment(); }
    RuntimeApartment(const RuntimeApartment&) = delete;
    RuntimeApartment& operator=(const RuntimeApartment&) = delete;
    RuntimeApartment(RuntimeApartment&&) = delete;
    RuntimeApartment& operator=(RuntimeApartment&&) = delete;
};

MediaCommand CommandFor(SystemMediaTransportControlsButton button) {
    switch (button) {
    case SystemMediaTransportControlsButton::Play:
        return MediaCommand::Play;
    case SystemMediaTransportControlsButton::Pause:
        return MediaCommand::Pause;
    case SystemMediaTransportControlsButton::Stop:
        return MediaCommand::Stop;
    case SystemMediaTransportControlsButton::Next:
        return MediaCommand::Next;
    case SystemMediaTransportControlsButton::Previous:
        return MediaCommand::Prev;
    default:
        return MediaCommand::None;
    }
}

void UpdateTrack(const SystemMediaTransportControls& controls, const Track& track, const std::vector<uint8_t>& cover) {
    auto const updater = controls.DisplayUpdater();
    updater.Type(MediaPlaybackType::Music);
    updater.MusicProperties().Title(winrt::to_hstring(track.title));
    updater.MusicProperties().Artist(winrt::to_hstring(track.artist));
    updater.MusicProperties().AlbumTitle(winrt::to_hstring(track.album));
    if (cover.empty()) {
        updater.Thumbnail(nullptr);
    } else {
        InMemoryRandomAccessStream const stream;
        DataWriter const writer(stream);
        writer.WriteBytes(winrt::array_view<const uint8_t>(cover.data(), cover.data() + cover.size()));
        auto const stored = writer.StoreAsync();
        if (stored == nullptr) winrt::throw_hresult(E_FAIL);
        auto const info = stored.as<winrt::Windows::Foundation::IAsyncInfo>();
        if (info == nullptr) winrt::throw_hresult(E_NOINTERFACE);
        auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (info.Status() == winrt::Windows::Foundation::AsyncStatus::Started) {
            if (std::chrono::steady_clock::now() >= deadline) {
                info.Cancel();
                winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        auto* const operation = static_cast<ABI::Windows::Foundation::IAsyncOperation<UINT32>*>(winrt::get_abi(stored));
        if (operation == nullptr) winrt::throw_hresult(E_POINTER);
        UINT32 written = 0;
        winrt::check_hresult(operation->GetResults(&written));
        if (written != cover.size()) winrt::throw_hresult(E_FAIL);
        writer.DetachStream();
        auto const factory =
            winrt::get_activation_factory<RandomAccessStreamReference, IRandomAccessStreamReferenceStatics>();
        if (factory == nullptr) winrt::throw_hresult(E_NOINTERFACE);
        auto const thumbnail = factory.CreateFromStream(stream);
        if (thumbnail == nullptr) winrt::throw_hresult(E_FAIL);
        updater.Thumbnail(thumbnail);
    }
    updater.Update();
}

}  // namespace

Smtc::Smtc() = default;
Smtc::~Smtc() {
    shutdown();
}

bool Smtc::init(HWND hwnd) {
    if (m_thread.joinable()) return true;
    if (hwnd == nullptr || IsWindow(hwnd) == 0) return false;
    m_quit = false;
    m_command->store(0);
    {
        std::scoped_lock const lock(m_mutex);
        m_jobs.clear();
        m_acceptJobs = true;
    }
    try {
        m_thread = std::thread([this, hwnd] { threadMain(hwnd); });
    } catch (...) {
        std::scoped_lock const lock(m_mutex);
        m_acceptJobs = false;
        throw;
    }
    return true;
}

void Smtc::shutdown() {
    {
        std::scoped_lock const lock(m_mutex);
        m_acceptJobs = false;
        m_jobs.clear();
        m_quit = true;
    }
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
    m_ready = false;
    m_command->store(0);
}

void Smtc::enqueue(Job job) {
    {
        std::scoped_lock const lock(m_mutex);
        if (!m_acceptJobs) return;
        // Retain only the latest metadata and status. A slow or unavailable service must not grow memory.
        std::erase_if(m_jobs,
                      [&](const Job& queued) { return (queued.kind == Job::Status) == (job.kind == Job::Status); });
        m_jobs.push_back(std::move(job));
    }
    m_cv.notify_one();
}

void Smtc::setTrack(const Track& track, std::vector<uint8_t> cover) {
    Job job;
    job.kind = Job::Track;
    job.track = track;
    job.cover = std::move(cover);
    enqueue(std::move(job));
}

void Smtc::clearTrack() {
    Job job;
    job.kind = Job::Clear;
    enqueue(std::move(job));
}

void Smtc::setPlaying(bool playing) {
    Job job;
    job.kind = Job::Status;
    job.playing = playing;
    enqueue(std::move(job));
}

MediaCommand Smtc::poll() {
    return static_cast<MediaCommand>(m_command->exchange(0));
}

void Smtc::threadMain(HWND hwnd) {
    try {
        // The apartment outlives controls, event revoker, stream objects and the activation factory.
        const RuntimeApartment apartment;
        auto const interop =
            winrt::get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
        SystemMediaTransportControls controls{nullptr};
        for (int attempt = 0; !m_quit; ++attempt) {
            HRESULT const result =
                interop->GetForWindow(hwnd, winrt::guid_of<SystemMediaTransportControls>(), winrt::put_abi(controls));
            if (SUCCEEDED(result)) break;
            controls = nullptr;
            bool const registrationPending = result == HRESULT_FROM_WIN32(RPC_S_ALREADY_REGISTERED) ||
                                             result == HRESULT_FROM_WIN32(ERROR_ALREADY_REGISTERED);
            if (!registrationPending || attempt >= 7) winrt::throw_hresult(result);
            std::unique_lock<std::mutex> lock(m_mutex);
            if (m_cv.wait_for(lock, std::chrono::milliseconds(100 * (attempt + 1)), [&] { return m_quit.load(); }))
                break;
        }
        if (!m_quit && controls != nullptr) {
            auto const mailbox = m_command;
            auto const subscription = controls.ButtonPressed(
                winrt::auto_revoke, [mailbox](SystemMediaTransportControls const&,
                                              SystemMediaTransportControlsButtonPressedEventArgs const& args) {
                    MediaCommand const command = CommandFor(args.Button());
                    if (command != MediaCommand::None) mailbox->store(static_cast<int>(command));
                });
            try {
                controls.IsPlayEnabled(true);
                controls.IsPauseEnabled(true);
                controls.IsStopEnabled(true);
                controls.IsNextEnabled(true);
                controls.IsPreviousEnabled(true);
                controls.PlaybackStatus(MediaPlaybackStatus::Closed);
                controls.IsEnabled(true);
                m_ready = true;
                Log("media transport controls ready");
                for (;;) {
                    std::vector<Job> jobs;
                    {
                        std::unique_lock<std::mutex> lock(m_mutex);
                        m_cv.wait(lock, [&] { return m_quit.load() || !m_jobs.empty(); });
                        if (m_quit) break;
                        jobs.swap(m_jobs);
                    }
                    for (const Job& job : jobs) {
                        if (job.kind == Job::Track)
                            UpdateTrack(controls, job.track, job.cover);
                        else if (job.kind == Job::Clear) {
                            controls.DisplayUpdater().ClearAll();
                            controls.PlaybackStatus(MediaPlaybackStatus::Closed);
                        } else if (job.kind == Job::Status)
                            controls.PlaybackStatus(job.playing ? MediaPlaybackStatus::Playing
                                                                : MediaPlaybackStatus::Paused);
                    }
                }
                controls.DisplayUpdater().ClearAll();
                controls.PlaybackStatus(MediaPlaybackStatus::Closed);
                controls.IsEnabled(false);
            } catch (...) {
                // Disable the successfully acquired service even if an update throws.
                try {
                    controls.IsEnabled(false);
                } catch (const winrt::hresult_error& error) {
                    Log("media transport controls cleanup failed: {}", Narrow(error.message().c_str()));
                }
                throw;
            }
        }
    } catch (const winrt::hresult_error& error) {
        Log("media transport controls unavailable (0x{:08X}): {}", static_cast<unsigned long>(error.code().value),
            Narrow(error.message().c_str()));
    } catch (const std::exception& error) {
        Log("media transport controls failed: {}", error.what());
    }
    m_ready = false;
    std::scoped_lock const lock(m_mutex);
    m_acceptJobs = false;
    m_jobs.clear();
}

}  // namespace vw
