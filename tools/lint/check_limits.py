"""Checks the project's size limits on the files it is given (used as a pre-commit hook).

Rules:
  * production C++: 400 lines / 100 characters;
  * headers and inline implementations: 300 lines / 100 characters;
  * test C++: 500 lines / 120 characters;
  * build/configuration scripts: 450 lines / 120 characters.

Exit code 0 when every file passes, 1 otherwise. Each problem is printed as <path>:<line>: <message>.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

def limits(path: Path) -> tuple[int, int]:
    suffix = path.suffix.lower()
    if suffix in {".h", ".hpp", ".tpp", ".inl"}:
        return 300, 100
    if suffix in {".c", ".cpp"}:
        return (500, 120) if "tests" in path.parts else (400, 100)
    return 450, 120


def check_file(path: Path) -> list[str]:
    problems: list[str] = []
    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError as err:
        return [f"{path}:1: not valid UTF-8 ({err.reason} at byte {err.start})"]
    except OSError as err:
        return [f"{path}:1: cannot be read ({err.strerror})"]

    lines = text.splitlines()
    max_lines, max_columns = limits(path)
    if len(lines) > max_lines:
        problems.append(f"{path}:{max_lines + 1}: file has {len(lines)} lines (limit {max_lines})")
    for number, line in enumerate(lines, start=1):
        if len(line) > max_columns:
            problems.append(f"{path}:{number}: line is {len(line)} characters (limit {max_columns})")
    return problems


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="*", type=Path, help="files to check")
    args = parser.parse_args(argv)

    problems: list[str] = []
    for path in args.files:
        problems.extend(check_file(path))
    for problem in problems:
        print(problem)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
