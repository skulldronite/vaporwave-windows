"""Run every installed gate over tracked and new first-party files exactly once."""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path


def git_environment() -> dict[str, str]:
    env = os.environ.copy()
    parameters = env.get("GIT_CONFIG_PARAMETERS", "")
    # Python on Windows can lose empty environment values. Preserve Git's empty resets too.
    for index in range(int(env.pop("GIT_CONFIG_COUNT", "0"))):
        key = env.pop(f"GIT_CONFIG_KEY_{index}")
        value = env.pop(f"GIT_CONFIG_VALUE_{index}", "")
        parameter = (key + "=" + value).replace("'", "'\\''")
        parameters += " '" + parameter + "'"
    if parameters.strip():
        env["GIT_CONFIG_PARAMETERS"] = parameters.strip()
    return env


def main() -> int:
    root = Path(__file__).resolve().parents[2]
    env = git_environment()
    output = subprocess.check_output(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=root, env=env
    )
    files = sorted(set(path for path in output.decode("utf-8").split("\0") if path))
    if not files:
        raise RuntimeError("No repository inputs were found; refusing an empty audit")
    command = [sys.executable, "-I", "-m", "pre_commit", "run", "--show-diff-on-failure", "--files", *files]
    return subprocess.call(command, cwd=root, env=env)


if __name__ == "__main__":
    raise SystemExit(main())
