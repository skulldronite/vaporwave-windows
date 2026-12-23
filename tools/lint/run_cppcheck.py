"""Capture all Cppcheck diagnostics and reject findings or incomplete scanner output."""

from __future__ import annotations

import argparse
import json
import subprocess
import xml.etree.ElementTree as ET
from pathlib import Path

import importlib.util

spec = importlib.util.spec_from_file_location(
    "cppcheck_coverage", Path(__file__).with_name("cppcheck_coverage.py"))
if spec is None or spec.loader is None:
    raise RuntimeError("Cppcheck coverage helper could not be loaded")
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cppcheck", required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    directory = args.evidence
    cache = directory / "cache"
    cache.mkdir(parents=True, exist_ok=True)
    models = helper.model_evidence(Path(args.cppcheck))
    manifest = json.loads((directory / "header-resolution.json").read_text(encoding="utf-8"))
    sources = json.loads((directory / "compile_commands.json").read_text(encoding="utf-8"))
    command = [args.cppcheck, f"--project={directory / 'compile_commands.json'}",
               "--enable=all", "--inconclusive",
               "--check-level=exhaustive", "--library=" + models["std"]["path"],
               "--library=" + models["windows"]["path"], "--platform=win64",
               "--std=c++20", "--suppress=*:*lame-4.1*", "--error-exitcode=1", "--xml", "--xml-version=2",
               f"--cppcheck-build-dir={cache}", "-j2"]
    (directory / "command.json").write_text(json.dumps(command, indent=2) + "\n", encoding="utf-8")
    with (directory / "progress.log").open("wb") as progress, (directory / "results.xml").open("wb") as errors:
        result = subprocess.run(command, stdout=progress, stderr=errors, check=False)
    raw_output = (directory / "results.xml").read_text(encoding="utf-8-sig")
    progress_output = (directory / "progress.log").read_text(encoding="utf-8-sig")
    execution_failed = any(message in raw_output + progress_output for message in
                           ("Failed to execute", "failed to execute", "Clang failed", "syntax error"))
    compiler_errors = []
    for error_file in cache.glob("*.clang-stderr"):
        content = error_file.read_text(encoding="utf-8-sig", errors="replace")
        if "error:" in content or "warning:" in content:
            compiler_errors.append(str(error_file))
    diagnostics = list(ET.parse(directory / "results.xml").getroot().findall("./errors/error"))
    findings = []
    coverage = []
    dependency_findings = []
    header_notices = []
    for entry in diagnostics:
        if entry.get("id") == "checkersReport":
            coverage.append(dict(entry.attrib))
            continue
        if helper.dependency_diagnostic(entry, Path(manifest["root"])):
            dependency_findings.append({**entry.attrib,
                "locations": [dict(loc.attrib) for loc in entry.findall("location")]})
            continue
        notice = helper.external_header(entry, manifest)
        if notice is not None:
            header_notices.append(notice)
        else:
            findings.append({**entry.attrib,
                             "locations": [dict(loc.attrib) for loc in entry.findall("location")]})
    incomplete = not coverage or any("critical errors" in item.get("msg", "").lower() for item in coverage)
    source_coverage = helper.source_coverage(progress_output, sources)
    covered = source_coverage["complete"]
    dependency_report = {"diagnostics": dependency_findings, "count": len(dependency_findings),
                         "scope": "Owner-approved separate upstream report; third_party unchanged",
                         "reviewStatus": "Diagnostics are not confirmed defects"}
    (directory / "dependency-report.json").write_text(
        json.dumps(dependency_report, indent=2) + "\n", encoding="utf-8")
    summary = {"exit": result.returncode, "findings": findings, "coverage": coverage,
               "externalHeaderNotices": header_notices, "libraryModels": models,
               "expectedSources": len(sources), "allSourcesProcessed": covered,
               "sourceCoverage": source_coverage, "dependencyReport": dependency_report,
               "compiler_errors": compiler_errors, "execution_failed": execution_failed,
               "complete": result.returncode in (0, 1) and not incomplete and not execution_failed
               and not compiler_errors and covered and not findings}
    (directory / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print((directory / "results.xml").read_text(encoding="utf-8-sig"))
    print(f"External header notices retained with resolution/model evidence: {len(header_notices)}")
    print(f"Separate dependency diagnostics: {len(dependency_findings)}; third_party unchanged")
    print(f"Cppcheck: {len(findings)} first-party findings; complete={summary['complete']}; evidence={directory}")
    return 1 if not summary["complete"] or findings else 0


if __name__ == "__main__":
    raise SystemExit(main())
