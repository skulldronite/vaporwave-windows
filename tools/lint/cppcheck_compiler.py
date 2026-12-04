"""Read architecture/compiler predefined macros from the actual selected MSVC compiler."""

from __future__ import annotations

import json
import re
import subprocess
from pathlib import Path


MACROS = ("_WIN32", "_WIN64", "_M_X64", "_M_AMD64", "_MSC_VER", "_MSC_FULL_VER",
          "_MSVC_LANG", "__cplusplus")


def compiler_defines(directory: Path) -> list[str]:
    probe = directory / "compiler-macros.cpp"
    lines = ["#define VW_STRINGIFY_DETAIL(x) #x",
             "#define VW_STRINGIFY(x) VW_STRINGIFY_DETAIL(x)"]
    for name in MACROS:
        lines.extend((f"#ifdef {name}", f'VW_DEFINE "{name}" VW_STRINGIFY({name})', "#endif"))
    probe.write_text("\n".join(lines) + "\n", encoding="utf-8")
    command = ["cl.exe", "/nologo", "/EP", "/TP", "/std:c++20", "/Zc:__cplusplus", str(probe)]
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    (directory / "compiler-macros.stdout").write_bytes(result.stdout)
    (directory / "compiler-macros.stderr").write_bytes(result.stderr)
    output = result.stdout.decode("utf-8-sig")
    stderr = result.stderr.decode("utf-8-sig")
    if result.returncode != 0 or "warning" in (output + stderr).lower():
        raise RuntimeError("Compiler macro discovery failed; see compiler-macros evidence")
    values = dict(re.findall(r'VW_DEFINE\s+"(\w+)"\s+"([0-9]+L?)"', output))
    if not all(name in values for name in MACROS):
        raise RuntimeError("Incomplete x64 MSVC predefined-macro evidence")
    (directory / "compiler-macros.json").write_text(
        json.dumps({"command": command, "defines": values}, indent=2) + "\n", encoding="utf-8")
    return ["-D" + name + "=" + value for name, value in values.items()]
