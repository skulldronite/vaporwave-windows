"""Prepare first-party native Cppcheck commands and an external-header resolution manifest."""

from __future__ import annotations

import argparse
import importlib.util
import json
import os
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--database", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    includes = [p for p in os.environ.get("INCLUDE", "").split(";") if p]
    if not includes:
        raise RuntimeError("The Visual Studio/SDK include environment is missing")
    spec = importlib.util.spec_from_file_location(
        "cppcheck_compiler", Path(__file__).with_name("cppcheck_compiler.py"))
    if spec is None or spec.loader is None:
        raise RuntimeError("Cppcheck compiler helper could not be loaded")
    compiler = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compiler)
    definitions = compiler.compiler_defines(args.output.parent)
    commands = json.loads(args.database.read_text(encoding="utf-8-sig"))
    selected = []
    seen = set()
    for row in commands:
        source = Path(row["file"]).resolve()
        if source.suffix.lower() not in {".c", ".cc", ".cpp", ".cxx"}:
            continue
        relative = source.relative_to(root)
        if relative.parts[0] not in {"app", "src", "tests", "tools"} or source in seen:
            continue
        seen.add(source)
        # The native parser uses std.cfg and windows.cfg rather than SDK implementation headers.
        # Keep every project/vendor include directory and the exact configuration defines.
        row["command"] = row["command"].replace("-external:I", "-I").replace("/external:I", "-I")
        row["command"] += " " + " ".join(definitions)
        selected.append(row)
    if not selected:
        raise RuntimeError("No first-party compilation commands were found")
    args.output.write_text(json.dumps(selected, indent=2) + "\n", encoding="utf-8")
    manifest = {"root": str(root), "externalIncludePaths": includes,
                "modelPolicy": "Cppcheck std.cfg and windows.cfg; no fabricated compiler feature macros"}
    args.output.with_name("header-resolution.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Prepared all {len(selected)} unique first-party translation units")


if __name__ == "__main__":
    main()
