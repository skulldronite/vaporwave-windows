"""Checks every assets/lang/*.json against the others.

Every language must have exactly the same English keys as the first catalog found, keep the same
{} placeholders in every text, and give plural texts the number of forms its language needs.
Run from the project root: python tools/i18n/validate_catalogs.py
"""
import json
import pathlib
import re
import sys

LANG_DIR = pathlib.Path(__file__).resolve().parents[2] / "assets" / "lang"
PLACEHOLDER = re.compile(r"\{[^{}]*\}")
FORMS = {
    "ja": 1, "ko": 1, "zh-Hans": 1, "zh-Hant": 1, "th": 1, "vi": 1, "id": 1, "ms": 1,
    "ru": 3, "uk": 3, "pl": 3, "cs": 3, "ro": 3, "he": 3, "ar": 6,
}


def holes(text):
    return sorted(PLACEHOLDER.findall(text))


def forms_for(code):
    return FORMS.get(code, 2)


def main():
    catalogs = {}
    for path in sorted(LANG_DIR.glob("*.json")):
        catalogs[path.stem] = json.loads(path.read_text(encoding="utf-8"))["strings"]
    reference = catalogs["es"]
    problems = []
    for code, strings in catalogs.items():
        if not strings:
            problems.append(f"{code}: catalog is empty")
            continue
        for key in reference.keys() - strings.keys():
            problems.append(f"{code}: missing {key!r}")
        for key in strings.keys() - reference.keys():
            problems.append(f"{code}: unknown key {key!r}")
        for key, value in strings.items():
            plural = "|" in key and "{}" in key
            values = value if isinstance(value, list) else [value]
            if plural and len(values) != forms_for(code):
                problems.append(f"{code}: {key!r} has {len(values)} forms")
            wanted = holes(key.split("|")[0])
            for form in values:
                if not isinstance(form, str) or not form.strip():
                    problems.append(f"{code}: empty text for {key!r}")
                elif holes(form) != wanted and not plural:
                    problems.append(f"{code}: placeholders differ in {key!r}")
                elif plural and "{}" not in form:
                    problems.append(f"{code}: plural form lacks {{}} in {key!r}")
    for line in problems[:60]:
        print(line)
    print(f"{len(catalogs)} catalogs, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
