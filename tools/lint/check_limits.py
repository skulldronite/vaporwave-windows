"""Checks the project's size limits on the files it is given (used as a pre-commit hook).

Rules:
  * no file longer than 450 lines;
  * no line longer than 120 characters (line endings not counted; tabs count as one character).

Exit code 0 when every file passes, 1 otherwise. Each problem is printed as <path>:<line>: <message>.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

MAX_LINES = 450
MAX_COLUMNS = 120


def check_file(path: Path) -> list[str]:
    problems: list[str] = []
    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError as err:
        return [f"{path}:1: not valid UTF-8 ({err.reason} at byte {err.start})"]
    except OSError as err:
        return [f"{path}:1: cannot be read ({err.strerror})"]

    lines = text.splitlines()
    if len(lines) > MAX_LINES:
        problems.append(f"{path}:{MAX_LINES + 1}: file has {len(lines)} lines (limit {MAX_LINES})")
    for number, line in enumerate(lines, start=1):
        if len(line) > MAX_COLUMNS:
            problems.append(f"{path}:{number}: line is {len(line)} characters (limit {MAX_COLUMNS})")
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
