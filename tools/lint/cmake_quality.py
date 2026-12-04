"""Run the pinned CMake formatter or linter on all maintained CMake inputs."""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("format", "lint"))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    files = [root / "CMakeLists.txt", root / "tests/CMakeLists.txt"]
    files.extend(sorted((root / "cmake").glob("*.cmake")))
    module = "cmakelang.format" if args.mode == "format" else "cmakelang.lint"
    command = [sys.executable, "-I", "-m", module]
    if args.mode == "format":
        command.append("--check")
    command.extend(["-c", str(root / ".cmake-format.yaml"), "--"])
    command.extend(map(str, files))
    return subprocess.call(command, cwd=root)


if __name__ == "__main__":
    raise SystemExit(main())
