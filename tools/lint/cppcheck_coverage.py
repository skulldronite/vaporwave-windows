"""Validate native Cppcheck coverage and retain independently resolved external-header notices."""

from __future__ import annotations

import hashlib
import re
import xml.etree.ElementTree as ET
from pathlib import Path


STANDARD_HEADERS = set("""
algorithm any array atomic barrier bit bitset cassert ccomplex cctype cerrno cfenv cfloat
charconv chrono cinttypes ciso646 climits clocale cmath codecvt compare complex concepts
condition_variable coroutine csetjmp csignal cstdalign cstdarg cstdbool cstddef cstdint
cstdio cstdlib cstring ctgmath ctime cuchar cwchar cwctype deque exception execution
filesystem format forward_list fstream functional future initializer_list iomanip ios
iosfwd iostream istream iterator latch limits list locale map memory memory_resource
mutex new numbers numeric optional ostream queue random ranges ratio regex scoped_allocator
semaphore set shared_mutex source_location span sstream stack stdexcept stop_token streambuf
string string_view strstream syncstream system_error thread tuple type_traits typeindex
typeinfo unordered_map unordered_set utility valarray variant vector version assert.h
complex.h ctype.h errno.h fenv.h float.h inttypes.h iso646.h limits.h locale.h math.h
setjmp.h signal.h stdalign.h stdarg.h stdbool.h stddef.h stdint.h stdio.h stdlib.h
stdnoreturn.h string.h tgmath.h threads.h time.h uchar.h wchar.h wctype.h
""".split())


def model_evidence(executable: Path) -> dict[str, dict[str, str]]:
    models = {}
    for name in ("std", "windows"):
        path = executable.parent / "cfg" / (name + ".cfg")
        data = path.read_bytes()
        root = ET.fromstring(data)
        if root.tag != "def" or len(root) == 0:
            raise RuntimeError(f"Missing or empty Cppcheck library model: {path}")
        models[name] = {"path": str(path), "sha256": hashlib.sha256(data).hexdigest()}
    return models


def external_header(entry: ET.Element, manifest: dict) -> dict | None:
    # Only informational system-include notices can be metadata. Project includes always fail.
    if entry.get("id") != "missingIncludeSystem" or entry.get("severity") != "information":
        return None
    match = re.search(r"Include file: <([^>]+)> not found", entry.get("msg", ""))
    if match is None:
        return None
    header = match[1]
    relative = Path(header)
    if relative.is_absolute() or ".." in relative.parts:
        return None
    for directory in manifest["externalIncludePaths"]:
        candidate = (Path(directory) / relative).resolve()
        if not candidate.is_file():
            continue
        root = Path(manifest["root"]).resolve()
        if candidate.is_relative_to(root):
            return None
        if header in STANDARD_HEADERS:
            model = "std"
        elif "windows kits" in str(candidate).lower() and candidate.suffix.lower() == ".h":
            model = "windows"
        else:
            return None
        return {"notice": dict(entry.attrib), "header": str(candidate), "model": model,
                "locations": [dict(location.attrib) for location in entry.findall("location")],
                "scope": "External implementation is modelled, not analysed by this native pass"}
    return None


def dependency_diagnostic(entry: ET.Element, root: Path) -> bool:
    locations = entry.findall("location")
    if not locations:
        return False
    dependency_root = (root / "third_party").resolve()
    return all(Path(location.get("file", "")).resolve().is_relative_to(dependency_root)
               for location in locations)


def source_coverage(progress: str, sources: list[dict]) -> dict:
    def normalized(path: str) -> str:
        return Path(path).resolve().as_posix().casefold()

    expected = {normalized(row["file"]) for row in sources}
    observed = set()
    for path in re.findall(r"(?m)^Checking (.+?) \.\.\.$", progress):
        if Path(path).suffix.lower() in {".c", ".cc", ".cpp", ".cxx"}:
            observed.add(normalized(path))
    counts = re.findall(r"(\d+)/(\d+) files checked", progress)
    count_complete = bool(counts) and tuple(map(int, counts[-1])) == (len(expected), len(expected))
    return {"complete": count_complete and observed == expected,
            "missing": sorted(expected - observed), "unexpected": sorted(observed - expected),
            "processedSources": len(observed), "expectedSources": len(expected)}
