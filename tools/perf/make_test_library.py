"""Makes a synthetic music library for the frame-rate regression run (tools/perf/perf.ps1).

    python -I tools/perf/make_test_library.py [--out <folder>] [--songs 1700] [--seed 1]

It writes, under --out (default %TEMP%\\vw-perf-library):
  music\\<artist>\\<album>\\NN.wav   tagged PCM WAV files (title, artist, album, genre, year, track number in a
                                   RIFF LIST/INFO chunk, which the app's tag reader understands)
  music\\<artist>\\<album>\\cover.png  one picture per album, picked up as folder art by the app
  data\\state.json                  settings that point the app at the music folder
  data\\library_cache.json          written by the app itself: the script starts Vaporwave.exe once on this data
                                   folder (VAPORWAVE_DATA_DIR, VW_NOREG) and closes it when the scan is saved

Then:  powershell -ExecutionPolicy Bypass -File tools\\perf\\perf.ps1 -DataDir <out>\\data

The songs are 2 s long, except the one the app plays first (the first path in its sort order), which lasts long
enough for the whole run, so the playing song never changes while frames are measured. The same seed always gives
the same library. The output folder is only ever replaced when it carries this script's marker file.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import random
import shutil
import struct
import subprocess
import sys
import time
import zlib
from dataclasses import dataclass
from pathlib import Path

MARKER = ".vw-test-library"
SAMPLE_RATE = 8000  # mono 16-bit: small files, and the app resamples to the device rate anyway
SHORT_SECONDS = 2
LONG_SECONDS = 150  # longer than a perf run (about 15 s of scenarios after start-up)
COVER_PX = 600  # about the size of a typical embedded cover
SCAN_TIMEOUT_S = 180
CLOSE_TIMEOUT_S = 20

ARTIST_WORDS = [
    "Neon", "Crystal", "Midnight", "Velvet", "Chrome", "Pastel", "Ocean", "Sunset", "Digital", "Palm", "Lunar",
    "Arcade", "Mirage", "Echo", "Prism", "Satin", "Static", "Cascade", "Holo", "Saturn", "Marble", "Silk",
]
ARTIST_SUFFIXES = ["Dreams", "Systems", "Club", "Tapes", "Collective", "FM", "Plaza", "Tower", "Lagoon", "Ensemble"]
TITLE_WORDS = [
    "Afterglow", "Boulevard", "Cassette", "Daylight", "Escalator", "Fountain", "Galleria", "Horizon", "Island",
    "Jacuzzi", "Kaleidoscope", "Lobby", "Mall", "Nightdrive", "Overpass", "Pool", "Quartz", "Rooftop", "Skyline",
    "Telephone", "Utopia", "Vista", "Waterfront", "Xerox", "Yacht", "Zenith", "Memory", "Forever", "Signal", "Blue",
]
# A share of names outside ASCII, as real libraries have: Japanese, accented Latin.
WIDE_WORDS = ["夜の街", "シティポップ", "Café", "東京",
              "Señorita", "夏の終わり", "München", "海辺"]
GENRES = ["Vaporwave", "Synthwave", "City Pop", "Future Funk", "Lo-Fi", "Chillwave", "Ambient", "Electronic"]


@dataclass(frozen=True)
class Song:
    path: Path
    title: str
    artist: str
    album: str
    genre: str
    year: int
    track_no: int


def pick_name(rng: random.Random, words: list[str], count: int) -> str:
    chosen = [rng.choice(words) for _ in range(count)]
    if rng.random() < 0.08:
        chosen[rng.randrange(count)] = rng.choice(WIDE_WORDS)
    return " ".join(chosen)


def plan_library(rng: random.Random, music: Path, total: int) -> list[Song]:
    """Artists with 1-4 albums of 8-16 songs each, until exactly `total` songs exist."""
    songs: list[Song] = []
    artist_no = 0
    while len(songs) < total:
        artist_no += 1
        artist = f"{rng.choice(ARTIST_WORDS)} {rng.choice(ARTIST_SUFFIXES)}"
        for album_no in range(1, rng.randint(1, 4) + 1):
            if len(songs) >= total:
                break
            album = pick_name(rng, TITLE_WORDS, rng.randint(1, 3))
            genre = rng.choice(GENRES)
            year = rng.randint(1982, 2025)
            folder = music / f"{artist_no:03d} {artist}" / f"{album_no:02d} {album}"
            for track_no in range(1, min(rng.randint(8, 16), total - len(songs)) + 1):
                title = pick_name(rng, TITLE_WORDS, rng.randint(1, 4))
                songs.append(Song(folder / f"{track_no:02d}.wav", title, artist, album, genre, year, track_no))
    return songs


def info_chunk(song: Song) -> bytes:
    """RIFF LIST/INFO with UTF-8 text, each value NUL-terminated and padded to an even length."""
    fields = [("INAM", song.title), ("IART", song.artist), ("IPRD", song.album), ("IGNR", song.genre),
              ("ICRD", str(song.year)), ("ITRK", str(song.track_no))]
    body = bytearray(b"INFO")
    for key, value in fields:
        data = value.encode("utf-8") + b"\x00"
        body += key.encode("ascii") + struct.pack("<I", len(data)) + data
        if len(data) % 2:
            body += b"\x00"
    return b"LIST" + struct.pack("<I", len(body)) + bytes(body)


def tone_clip(seconds: int, notes: list[float]) -> bytes:
    """A quiet melody (about -20 dBFS), one note every 250 ms, so the spectrum and glow have something to show."""
    samples = bytearray()
    step = SAMPLE_RATE // 4
    for i in range(seconds * 4):
        freq = notes[i % len(notes)]
        for n in range(step):
            fade = min(1.0, n / 200, (step - n) / 200)
            value = int(3200 * fade * math.sin(2 * math.pi * freq * n / SAMPLE_RATE))
            samples += struct.pack("<h", value)
    return bytes(samples)


def write_wav(song: Song, pcm: bytes) -> None:
    fmt = struct.pack("<HHIIHH", 1, 1, SAMPLE_RATE, SAMPLE_RATE * 2, 2, 16)
    chunks = b"fmt " + struct.pack("<I", len(fmt)) + fmt + info_chunk(song)
    chunks += b"data" + struct.pack("<I", len(pcm)) + pcm + (b"\x00" if len(pcm) % 2 else b"")
    song.path.write_bytes(b"RIFF" + struct.pack("<I", 4 + len(chunks)) + b"WAVE" + chunks)


def png_chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def write_cover(path: Path, rng: random.Random) -> None:
    """A two-colour horizontal gradient, brightened towards the top and darkened towards the bottom."""
    left = [rng.randint(30, 230) for _ in range(3)]
    right = [rng.randint(30, 230) for _ in range(3)]
    row = bytearray()
    for x in range(COVER_PX):
        t = x / (COVER_PX - 1)
        row += bytes(int(a + (b - a) * t) for a, b in zip(left, right, strict=True))
    base = bytes(row)
    tables: dict[int, bytes] = {}
    rows = []
    for y in range(COVER_PX):
        shift = int(60 - 120 * y / (COVER_PX - 1))
        if shift not in tables:
            tables[shift] = bytes(min(255, max(0, v + shift)) for v in range(256))
        rows.append(b"\x00" + base.translate(tables[shift]))  # filter type 0, then the RGB row
    header = struct.pack(">IIBBBBB", COVER_PX, COVER_PX, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header)
    png += png_chunk(b"IDAT", zlib.compress(b"".join(rows), 6)) + png_chunk(b"IEND", b"")
    path.write_bytes(png)


def prepare_output(out: Path) -> None:
    """Creates `out`, or replaces it only if this script made it (the marker file is there)."""
    if out.exists():
        if not (out / MARKER).is_file():
            if any(out.iterdir()):
                raise SystemExit(f"{out} exists and was not made by this script; choose another --out.")
        else:
            shutil.rmtree(out)
    out.mkdir(parents=True, exist_ok=True)
    (out / MARKER).write_text("Made by tools/perf/make_test_library.py; safe to delete.\n", encoding="utf-8")


def generate(out: Path, total: int, seed: int) -> tuple[Path, Path, int]:
    rng = random.Random(seed)
    music = out / "music"
    data = out / "data"
    songs = plan_library(rng, music, total)
    # The app sorts its library by the UTF-8 path and plays the first entry when nothing was playing before.
    first = min(songs, key=lambda s: str(s.path).encode("utf-8"))
    clips = [tone_clip(SHORT_SECONDS, [rng.choice([220.0, 262.0, 294.0, 330.0, 392.0, 440.0]) * (1 + k % 3)
                                       for _ in range(8)]) for k in range(12)]
    long_clip = tone_clip(LONG_SECONDS, [262.0, 330.0, 392.0, 523.0, 392.0, 330.0])
    albums_done: set[Path] = set()
    for i, song in enumerate(songs):
        folder = song.path.parent
        if folder not in albums_done:
            folder.mkdir(parents=True, exist_ok=True)
            write_cover(folder / "cover.png", rng)
            albums_done.add(folder)
        write_wav(song, long_clip if song is first else clips[i % len(clips)])
    data.mkdir(parents=True, exist_ok=True)
    state = {"settings": {"folders": [str(music)]}}
    (data / "state.json").write_text(json.dumps(state, ensure_ascii=False, indent=1), encoding="utf-8")
    return music, data, len(albums_done)


def cached_track_count(cache: Path) -> int:
    try:
        return len(json.loads(cache.read_text(encoding="utf-8")).get("tracks", []))
    except (OSError, ValueError):
        return 0  # not written yet, or caught while the app replaces it


def prime_cache(exe: Path, data: Path, total: int) -> None:
    """Runs the app once on the data folder so it scans the music and saves library_cache.json, then closes it."""
    env = dict(os.environ, VAPORWAVE_DATA_DIR=str(data), VW_NOREG="1")
    cache = data / "library_cache.json"
    # Any --option marks a test run, which never joins or claims the single running instance.
    app = subprocess.Popen([str(exe), "--noleave"], env=env)
    try:
        deadline = time.monotonic() + SCAN_TIMEOUT_S
        while cached_track_count(cache) < total:
            if app.poll() is not None:
                raise SystemExit(f"Vaporwave exited during the scan (exit code {app.returncode}).")
            if time.monotonic() > deadline:
                raise SystemExit(f"The scan did not save {total} songs within {SCAN_TIMEOUT_S} s.")
            time.sleep(0.5)
        # taskkill without /F posts WM_CLOSE, so the app shuts down normally and saves its state.
        closed = subprocess.run(["taskkill", "/PID", str(app.pid)], capture_output=True, text=True, check=False)
        if closed.returncode != 0:
            raise SystemExit(f"Could not ask Vaporwave to close: {closed.stderr.strip() or closed.stdout.strip()}")
        try:
            app.wait(timeout=CLOSE_TIMEOUT_S)
        except subprocess.TimeoutExpired:
            raise SystemExit(f"Vaporwave did not close within {CLOSE_TIMEOUT_S} s.") from None
    finally:
        if app.poll() is None:
            app.kill()
            app.wait()


def main() -> int:
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", type=Path, default=Path(os.environ.get("TEMP", ".")) / "vw-perf-library")
    parser.add_argument("--songs", type=int, default=1700, help="number of songs (at least 250)")
    parser.add_argument("--seed", type=int, default=1, help="the same seed gives the same library")
    parser.add_argument("--exe", type=Path, default=root / "build" / "release" / "Vaporwave.exe")
    args = parser.parse_args()
    if args.songs < 250:
        parser.error("--songs must be at least 250, the smallest library perf.ps1 accepts")
    if not args.exe.is_file():
        parser.error(f"{args.exe} is missing; run build.ps1 first")
    out = args.out.resolve()

    started = time.monotonic()
    prepare_output(out)
    music, data, albums = generate(out, args.songs, args.seed)
    print(f"wrote {args.songs} songs in {albums} albums to {music}")
    prime_cache(args.exe, data, args.songs)
    print(f"library cache saved in {data} ({time.monotonic() - started:.0f} s)")
    print(f"next: powershell -ExecutionPolicy Bypass -File tools\\perf\\perf.ps1 -DataDir \"{data}\"")
    return 0


if __name__ == "__main__":
    sys.exit(main())
