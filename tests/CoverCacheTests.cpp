// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "TestSupport.h"
#include "core/App.h"
#include "gfx/Accent.h"
#include "gfx/BadCovers.h"
#include "gfx/CoverDiskCache.h"
#include "gfx/CoverMetrics.h"
#include "gfx/ImageCache.h"
#include "util/Apartment.h"
#include "util/Text.h"

#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <mutex>
#include <numeric>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace vw::tests {
namespace {
using Microsoft::WRL::ComPtr;
using namespace cr;
namespace fs = std::filesystem;

DecodedImage Sample(UINT side) {
  DecodedImage img;
  img.width = img.height = side;
  img.bgra.resize(size_t{side} * side * 4);
  for (size_t i = 0; i < img.bgra.size(); ++i)
    img.bgra[i] = static_cast<uint8_t>(i * 7 + 3);
  img.accent[0] = 0.25f;
  img.accent[1] = 0.5f;
  img.accent[2] = 0.75f;
  return img;
}

fs::path FreshDir(const char* name) {
  fs::path const dir = TestPath(name);
  std::error_code ec;
  fs::remove_all(dir, ec);
  return dir;
}

void DiskCacheRoundTrip() {
  fs::path const dir = FreshDir("cover-cache-a");
  DecodedImage const in = Sample(24);
  std::string const sig = CoverSignature("C:/music/a.mp3", 100, 5000, 42, 96);
  DecodedImage got;
  Check(!CoverDiskLoad(dir, sig, got), "nothing cached yet");
  CoverDiskStore(dir, sig, in);
  Check(CoverDiskLoad(dir, sig, got), "stored picture is found");
  Check(got.width == 24 && got.height == 24 && got.bgra == in.bgra, "pixels survive unchanged");
  Near(got.accent[0], 0.25, 1e-6);
  Near(got.accent[2], 0.75, 1e-6);
  Check(!CoverDiskLoad(dir, CoverSignature("C:/music/a.mp3", 100, 5000, 43, 96), got),
        "a changed file time is a different picture");
  Check(!CoverDiskLoad(dir, CoverSignature("C:/music/a.mp3", 100, 5000, 42, 48), got),
        "a different size is a different picture");
  DecodedImage const other = Sample(16);
  CoverDiskStore(dir, sig, other);
  Check(CoverDiskLoad(dir, sig, got) && got.width == 16, "storing again replaces the entry");
  // Existing VWC3 entries keep their pixels and refresh only stale accent metadata.
  fs::path entry;
  for (auto const& e : fs::directory_iterator(dir))
    if (e.path().extension() == L".vwc") entry = e.path();
  auto bytes = ReadText(entry);
  bytes[3] = '3';
  float const stale[3] = {0.5f, 0.5f, 0.5f};
  std::memcpy(bytes.data() + 12, stale, sizeof stale);
  WriteText(entry, bytes);
  Check(CoverDiskLoad(dir, sig, got), "legacy cache still loads without rereading the source");
  float expected[3] = {-1, 0, 0};
  ComputeAccent(other.bgra, expected, other.width);
  Check(got.bgra == other.bgra && ReadText(entry) == bytes,
        "legacy accent refresh preserves cached pixel files");
  for (int i = 0; i < 3; ++i)
    Near(got.accent[i], expected[i], 1e-6);
}

void DiskCacheRejectsDamage() {
  fs::path const dir = FreshDir("cover-cache-b");
  std::string const sig = CoverSignature("C:/music/b.mp3", 0, 900, 7, 96);
  CoverDiskStore(dir, sig, Sample(20));
  fs::path entry;
  for (auto const& e : fs::directory_iterator(dir))
    if (e.path().extension() == L".vwc") entry = e.path();
  Check(!entry.empty(), "entry file exists");
  std::string const bytes = ReadText(entry);
  DecodedImage got;
  WriteText(entry, bytes.substr(0, bytes.size() - 5));
  Check(!CoverDiskLoad(dir, sig, got), "a truncated entry is rejected");
  WriteText(entry, bytes + "xx");
  Check(!CoverDiskLoad(dir, sig, got), "an entry with trailing bytes is rejected");
  std::string bad = bytes;
  bad[0] = 'X';
  WriteText(entry, bad);
  Check(!CoverDiskLoad(dir, sig, got), "wrong magic is rejected");
  std::string huge(bytes);
  uint32_t const side = 100000;
  std::memcpy(huge.data() + 4, &side, 4);
  WriteText(entry, huge);
  Check(!CoverDiskLoad(dir, sig, got), "an absurd size is rejected");
  WriteText(entry, "");
  Check(!CoverDiskLoad(dir, sig, got), "an empty entry is rejected");
  DecodedImage const empty;
  CoverDiskStore(dir, CoverSignature("x", 0, 1, 1, 96), empty);
  Check(!CoverDiskLoad(dir, CoverSignature("x", 0, 1, 1, 96), got), "an empty picture is not kept");
}

void DiskCacheStaysBoundedWhileRunning() {
  struct Restore {
    Restore() = default;
    Restore(const Restore&) = delete;
    Restore& operator=(const Restore&) = delete;
    Restore(Restore&&) = delete;
    Restore& operator=(Restore&&) = delete;
    ~Restore() { CoverDiskSetLimit(0); }
  } const restore{};
  CoverDiskSetLimit(uint64_t{128} << 20U);
  auto const dir = FreshDir("cover-cache-budget");
  auto const image = Sample(512);
  for (int i = 0; i < 130; ++i)
    CoverDiskStore(dir, "budget-" + std::to_string(i), image);
  uintmax_t const bytes =
      std::accumulate(fs::directory_iterator(dir), fs::directory_iterator(), uintmax_t{0},
                      [](uintmax_t sum, auto const& entry) { return sum + entry.file_size(); });
  Check(bytes <= (uintmax_t{128} << 20U), "long-running writes stay within the disk cache budget");
  DecodedImage latest;
  Check(CoverDiskLoad(dir, "budget-129", latest), "trimming retains the newest cover");
  Check(!CoverDiskLoad(dir, "budget-0", latest),
        "trimming ages out old covers during the same run");
}

// A 800x800 JPEG: red grows left to right, green top to bottom, blue constant.
std::vector<uint8_t> MakeJpeg() {
  ComPtr<IWICImagingFactory> factory;
  Check(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&factory))),
        "WIC factory");
  constexpr UINT kSide = 800;
  // JPEG stores 24-bit colour, so the encoder swaps any other format for this one
  std::vector<uint8_t> pixels(size_t{kSide} * kSide * 3);
  for (UINT y = 0; y < kSide; ++y) {
    for (UINT x = 0; x < kSide; ++x) {
      uint8_t* p = &pixels[(size_t{y} * kSide + x) * 3];
      p[0] = 128;
      p[1] = static_cast<uint8_t>(y * 255 / kSide);
      p[2] = static_cast<uint8_t>(x * 255 / kSide);
    }
  }
  ComPtr<IStream> stream;
  stream.Attach(SHCreateMemStream(nullptr, 0));
  ComPtr<IWICBitmapEncoder> enc;
  ComPtr<IWICBitmapFrameEncode> frame;
  Check(SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr)),
        "JPEG encoder");
  WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
  Check(SUCCEEDED(frame->SetSize(kSide, kSide)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
            format == GUID_WICPixelFormat24bppBGR &&
            SUCCEEDED(frame->WritePixels(kSide, kSide * 3, static_cast<UINT>(pixels.size()),
                                         pixels.data())) &&
            SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit()),
        "write JPEG");
  STATSTG stat{};
  Check(SUCCEEDED(stream->Stat(&stat, STATFLAG_NONAME)), "JPEG size");
  std::vector<uint8_t> out(static_cast<size_t>(stat.cbSize.QuadPart));
  LARGE_INTEGER const zero{};
  Check(SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)), "rewind");
  ULONG read = 0;
  Check(SUCCEEDED(stream->Read(out.data(), static_cast<ULONG>(out.size()), &read)) &&
            read == out.size(),
        "read JPEG back");
  return out;
}

void JpegShrinksWhileDecoding() {
  const ComApartment apartment(COINIT_MULTITHREADED);
  Check(apartment.ok(), "COM for decoding");
  std::vector<uint8_t> const jpeg = MakeJpeg();
  DecodedImage const thumb = DecodeImageMemory(jpeg.data(), jpeg.size(), 96);
  Check(thumb.ok() && thumb.width == 96 && thumb.height == 96, "scaled to the width asked for");
  auto const px = [&thumb](UINT x, UINT y, int c) {
    return static_cast<int>(thumb.bgra[(size_t{y} * thumb.width + x) * 4 + static_cast<size_t>(c)]);
  };
  Check(std::abs(px(48, 48, 2) - 127) < 14 && std::abs(px(48, 48, 1) - 127) < 14,
        "centre colour is right after shrinking");
  Check(px(90, 48, 2) > px(5, 48, 2) + 120, "red still grows left to right");
  Check(px(48, 90, 1) > px(48, 5, 1) + 120, "green still grows top to bottom");
  Check(thumb.accent[0] >= 0, "dominant colour was computed");
  DecodedImage const full = DecodeImageMemory(jpeg.data(), jpeg.size(), 0);
  Check(full.ok() && full.width == 800 && full.height == 800, "no target keeps the full size");
  DecodedImage const odd = DecodeImageMemory(jpeg.data(), jpeg.size(), 799);
  Check(odd.ok() && odd.width == 799, "a target just under the size is still met exactly");
}

// A black-and-white PNG: tiny on disk whatever its size in memory.
std::vector<uint8_t> MakeBlankPng(UINT width, UINT height) {
  ComPtr<IWICImagingFactory> factory;
  ComPtr<IStream> stream;
  stream.Attach(SHCreateMemStream(nullptr, 0));
  ComPtr<IWICBitmapEncoder> enc;
  ComPtr<IWICBitmapFrameEncode> frame;
  Check(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr)),
        "PNG encoder");
  WICPixelFormatGUID format = GUID_WICPixelFormatBlackWhite;
  Check(SUCCEEDED(frame->SetSize(width, height)) && SUCCEEDED(frame->SetPixelFormat(&format)),
        "PNG size");
  UINT const stride = (width + 7) / 8;
  std::vector<uint8_t> row(stride);
  for (UINT y = 0; y < height; ++y)
    Check(SUCCEEDED(frame->WritePixels(1, stride, stride, row.data())), "PNG row");
  Check(SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit()), "finish PNG");
  STATSTG stat{};
  LARGE_INTEGER const zero{};
  Check(SUCCEEDED(stream->Stat(&stat, STATFLAG_NONAME)) &&
            SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)),
        "PNG rewind");
  std::vector<uint8_t> out(static_cast<size_t>(stat.cbSize.QuadPart));
  ULONG read = 0;
  Check(SUCCEEDED(stream->Read(out.data(), static_cast<ULONG>(out.size()), &read)), "read PNG");
  return out;
}

void OversizedPictureIsRefused() {
  const ComApartment apartment(COINIT_MULTITHREADED);
  auto const png = MakeBlankPng(8192, 8193);  // just over 256 MiB once decoded
  Check(!DecodeImageMemory(png.data(), png.size(), 0).ok(), "refused before the memory is taken");
  Check(DecodeImageMemory(png.data(), png.size(), 96).ok(), "shrunk to a thumbnail it is fine");
}

void FailingLoaderDoesNotEndTheProgram() {
  ImageCache cache;
  cache.init(nullptr, nullptr, 0, 1);
  bool answered = false;
  cache.request(
      "broken", []() -> DecodedImage { throw std::bad_alloc(); }, [&answered] { answered = true; });
  auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (!answered && std::chrono::steady_clock::now() < deadline) {
    cache.pump();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  Check(answered, "a cover that cannot be loaded is answered with no picture");
}

// A cover that was read but is not a picture is not read again this session; one that could not be
// read at all is (the share may be back), and a file that changed gets another try.
void BadCoversAreNotRetried() {
  const ComApartment apartment(COINIT_MULTITHREADED);
  Check(apartment.ok(), "COM for decoding");
  CoverForgetAllBad();
  std::vector<uint8_t> const jpeg = MakeJpeg();
  const auto path = TestPath("bad-cover.bin");
  WriteBytes(path, std::vector<uint8_t>(jpeg.size(), 0x55));  // same length, not a picture
  vw::Track track;
  track.path = vw::PathToUtf8(path);
  track.album = "Bad";
  track.albumKey = "bad|cover";
  track.cover.size = static_cast<uint32_t>(jpeg.size());
  track.mtime = 1001;
  auto const load = [](const vw::Track& t) {
    ItemData d;
    FillCover(d, t, 96);
    Check(d.imageLoader != nullptr, "a loader exists");
    return d.imageLoader();
  };
  std::string const sig = CoverSignature(track.path, 0, track.cover.size, track.mtime, 0);
  Check(!CoverKnownBad(sig) && !load(track).ok(), "garbage is not a picture");
  Check(CoverKnownBad(sig), "a picture that was read and rejected is remembered");
  WriteBytes(path, jpeg);  // the bytes are now fine, but the same file time means not re-read
  Check(!load(track).ok(), "a remembered picture is not read again");
  vw::Track changed = track;
  changed.mtime = 1002;  // the file changed: try again
  DecodedImage const again = load(changed);
  Check(again.ok() && again.width == 96, "a changed file is tried again");
  CoverForgetAllBad();
  Check(load(track).ok(), "forgetting the list allows a retry");
  vw::Track missing = track;
  missing.path = vw::PathToUtf8(TestPath("no-such-file.bin"));
  Check(!load(missing).ok() &&
            !CoverKnownBad(CoverSignature(missing.path, 0, missing.cover.size, missing.mtime, 0)),
        "a cover that could not be read is not remembered as bad");
}

void GroupSizesPersistAndInvalidate() {
  const ComApartment apartment(COINIT_MULTITHREADED);
  Check(apartment.ok(), "COM for persistent group artwork");
  auto const jpeg = MakeJpeg();
  auto const path = TestPath("group-embedded.bin");
  WriteBytes(path, jpeg);
  vw::Track track;
  track.path = PathToUtf8(path);
  track.album = "Group sizes";
  track.albumKey = "group-sizes";
  track.mtime = 2345;
  track.cover.size = static_cast<uint32_t>(jpeg.size());
  for (int const size : {256, 300, 320}) {
    ItemData data;
    FillCover(data, track, size);
    ResetCoverCounts();
    auto const first = data.imageLoader();
    auto const again =
        data.imageLoader();  // No memory cache: represents eviction or a new process.
    auto const counts = ReadCoverCounts();
    Check(first.ok() && again.bgra == first.bgra && std::cmp_equal(first.width, size),
          "group/detail cache retains the requested resolution");
    Check(counts.sourceReads == 1 && counts.decodes == 1 && counts.diskHits == 1,
          "cold group decode followed by persistent hit without source reread");
  }
  ItemData before, after;
  FillCover(before, track, 256);
  ++track.mtime;
  FillCover(after, track, 256);
  Check(before.imageKey != after.imageKey, "embedded source change invalidates memory key");
  ResetCoverCounts();
  Check(after.imageLoader().ok() && ReadCoverCounts().sourceReads == 1,
        "changed embedded source does not reuse stale disk entry");
}

void ExternalAndPlaylistSharePipeline() {
  const ComApartment apartment(COINIT_MULTITHREADED);
  Check(apartment.ok(), "COM for external artwork");
  auto const path = TestPath("external-and-custom.jpg");
  auto const jpeg = MakeJpeg();
  WriteBytes(path, jpeg);
  vw::Track track;
  track.cover.externalPath = PathToUtf8(path);
  for (int const size : {256, 320}) {
    ItemData song, playlist;
    FillCover(song, track, size);
    FillFileCover(playlist, track.cover.externalPath, size);
    Check(song.imageKey == playlist.imageKey, "external and playlist art share a cache identity");
    ResetCoverCounts();
    auto const first = song.imageLoader();
    auto const next = playlist.imageLoader();
    Check(first.ok() && std::cmp_equal(first.width, size) && next.bgra == first.bgra,
          "external and custom artwork persist at full card/header resolution");
    auto const counts = ReadCoverCounts();
    Check(counts.sourceReads == 1 && counts.decodes == 1 && counts.diskHits == 1,
          "custom art reuses persistent external decode");
    auto const oldTime = fs::last_write_time(path);
    fs::last_write_time(path, oldTime + std::chrono::seconds(1));
    ItemData changed;
    FillFileCover(changed, track.cover.externalPath, size);
    Check(changed.imageKey != song.imageKey, "external timestamp invalidates memory identity");
    ResetCoverCounts();
    Check(changed.imageLoader().ok() && ReadCoverCounts().sourceReads == 1,
          "external timestamp invalidates persistent entry");
  }
}

bool WaitFor(const std::function<bool()>& done, int ms) {
  auto const end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
  while (std::chrono::steady_clock::now() < end) {
    if (done()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return done();
}

// One worker is held busy while many requests arrive: only the newest ones may still run.
void ImageQueueKeepsNewest() {
  ImageCache cache;
  cache.init(nullptr, nullptr, 0, 1);
  std::mutex mtx;
  std::vector<std::string> order;
  std::atomic<bool> started{false}, release{false};
  int ready = 0;
  auto const record = [&](const std::string& key) {
    std::scoped_lock const lock(mtx);
    order.push_back(key);
  };
  cache.request(
      "first",
      [&] {
        started = true;
        WaitFor([&] { return release.load(); }, 5000);
        record("first");
        return DecodedImage{};
      },
      [&] { ++ready; });
  Check(WaitFor([&] { return started.load(); }, 5000), "the worker took the first job");
  for (int i = 0; i < 200; ++i) {
    std::string const key = "k" + std::to_string(i);
    cache.request(
        key,
        [&record, key = key] {
          record(key);
          return DecodedImage{};
        },
        [&] { ++ready; });
  }
  release = true;
  auto const count = [&] {
    std::scoped_lock const lock(mtx);
    return order.size();
  };
  Check(WaitFor([&] { return count() >= 97; }, 5000), "the kept requests run");
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  for (int i = 0; i < 50; ++i)
    cache.pump();  // each call stops after a couple of milliseconds
  std::scoped_lock const lock(mtx);
  Check(order.size() == 97, "the first job and only the newest 96 requests ran");
  std::set<std::string> const ran(order.begin(), order.end());
  Check(ran.contains("k199") && ran.contains("k104"), "the newest requests were kept");
  Check(!ran.contains("k103") && !ran.contains("k0"), "older requests were dropped");
  Check(ready == 97, "only kept requests are reported ready");
  cache.shutdown();
}

void ImageQueueAskedAgainGoesFirst() {
  ImageCache cache;
  cache.init(nullptr, nullptr, 0, 1);
  std::mutex mtx;
  std::vector<std::string> order;
  std::atomic<bool> started{false}, release{false};
  auto const loader = [&](const std::string& key) {
    return [&, key = key] {
      if (key == "first") {
        started = true;
        WaitFor([&] { return release.load(); }, 5000);
      }
      std::scoped_lock const lock(mtx);
      order.push_back(key);
      return DecodedImage{};
    };
  };
  cache.request("first", loader("first"), nullptr);
  Check(WaitFor([&] { return started.load(); }, 5000), "the worker took the first job");
  for (const char* key : {"x1", "x2", "x3"})
    cache.request(key, loader(key), nullptr);
  cache.request("x1", loader("x1"), nullptr);  // x1 is wanted again: it jumps the queue
  release = true;
  Check(WaitFor(
            [&] {
              std::scoped_lock const lock(mtx);
              return order.size() == 4;
            },
            5000),
        "all four jobs ran (the repeat did not queue a second copy)");
  std::scoped_lock const lock(mtx);
  Check(order[1] == "x1" && order[2] == "x3" && order[3] == "x2",
        "the repeated request moved to the front");
  cache.shutdown();
}

}  // namespace

std::span<const Case> CoverCacheCases() {
  static const Case cases[] = {
      {.name = "disk-cache-round-trip", .run = DiskCacheRoundTrip},
      {.name = "disk-cache-rejects-damage", .run = DiskCacheRejectsDamage},
      {.name = "disk-cache-stays-bounded", .run = DiskCacheStaysBoundedWhileRunning},
      {.name = "jpeg-shrinks-while-decoding", .run = JpegShrinksWhileDecoding},
      {.name = "bad-covers-not-retried", .run = BadCoversAreNotRetried},
      {.name = "oversized-picture", .run = OversizedPictureIsRefused},
      {.name = "failing-loader", .run = FailingLoaderDoesNotEndTheProgram},
      {.name = "group-sizes-persist-and-invalidate", .run = GroupSizesPersistAndInvalidate},
      {.name = "external-and-playlist-share-pipeline", .run = ExternalAndPlaylistSharePipeline},
      {.name = "image-queue-keeps-newest", .run = ImageQueueKeepsNewest},
      {.name = "image-queue-asked-again-goes-first", .run = ImageQueueAskedAgainGoesFirst}};
  return cases;
}
}  // namespace vw::tests
