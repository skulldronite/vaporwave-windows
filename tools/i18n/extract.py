# Builds the English template: every text the sources ask the translation lookups for.
#   python tools/i18n/extract.py [out.json]     (default: prints a summary only)
# Finds Tr / TrP / TrNoop / Fmt calls (one literal) and TrN calls (two literals: "one|other").
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from cxx_literals import sequences  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
CALL = re.compile(r'(?<![A-Za-z0-9_:])(?:vw::|cr::)?(Tr|TrP|TrNoop|Fmt|TrN)\(')
STRING = re.compile(r'L?"(?:[^"\\\n]|\\.)*"')


def arguments(text, open_at):
    """The top-level arguments of the call whose "(" is at open_at (as source text)."""
    args, depth, start, i, n = [], 0, open_at + 1, open_at, len(text)
    while i < n:
        c = text[i]
        if c == '"':
            m = STRING.match(text, i)
            i = m.end() if m else i + 1
            continue
        if c == "'":
            i = text.find("'", i + 2) + 1 or n
            continue
        if text.startswith('//', i):
            i = text.find('\n', i) % (n + 1) if text.find('\n', i) >= 0 else n
            continue
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
            if depth == 0:
                args.append(text[start:i])
                return args
        elif c == ',' and depth == 1:
            args.append(text[start:i])
            start = i + 1
        i += 1
    return args


def literals(arg):
    return [v for _s, _e, _p, v in sequences(arg) if v]


def sources():
    for base in ('app', 'src'):
        for p in sorted((ROOT / base).rglob('*')):
            if p.suffix in ('.cpp', '.h') and p.name != 'I18n.h':
                yield p


def extract():
    """Returns {key: [files]}; plural keys are "one|other"."""
    found = {}
    for path in sources():
        text = path.read_text(encoding='utf-8', errors='replace')
        rel = str(path.relative_to(ROOT))
        for m in CALL.finditer(text):
            args = arguments(text, m.end() - 1)
            if m.group(1) == 'TrN':
                one, other = (literals(args[1]), literals(args[2])) if len(args) > 2 else ([], [])
                keys = [a + '|' + b for a, b in zip(one, other)]
            else:
                keys = literals(args[0]) if args else []
            for key in keys:
                found.setdefault(key, []).append(rel)
    return found


if __name__ == '__main__':
    keys = extract()
    plurals = sum(1 for k in keys if '|' in k)
    print(f'{len(keys)} texts ({plurals} counted)')
    if len(sys.argv) > 1:
        Path(sys.argv[1]).write_text(
            json.dumps({k: sorted(set(v)) for k, v in sorted(keys.items())},
                       ensure_ascii=False, indent=1), encoding='utf-8')
