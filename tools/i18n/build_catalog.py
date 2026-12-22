# Turns a translator's draft into the catalog files assets/lang/<code>/1.json ... (see catalog_io.py).
#   python tools/i18n/build_catalog.py <code> <draft.tsv> [--order order.json]
#   python tools/i18n/build_catalog.py --resources      # rewrites app/lang.rc
# A draft has one line per text: "<number>¦<translation>"; a counted text has one translation
# per plural form of the language, each after a "¦". The number is the position of the English
# text in the order file (a JSON list of English texts; default: the sorted extract of the sources).
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import extract  # noqa: E402
import catalog_io  # noqa: E402

ROOT = extract.ROOT
FORMS = {'Other': 1, 'OneOther': 2, 'ZeroOneOne': 2, 'Arabic': 6}
SEPARATOR = '\u00a6'  # the broken bar between the number and the translations
PLACEHOLDER = re.compile(r'\{[^{}]*\}')


def language_table():
    text = (ROOT / 'src/util/I18n.cpp').read_text(encoding='utf-8')
    return {m.group(1): m.group(2) for m in re.finditer(
        r'\{"([A-Za-z-]+)", L"[^"]*", "[^"]*", PluralRule::(\w+)', text)}


def shape(text):
    """The placeholders of a text, without positions: {} and {0} count the same."""
    return sorted(re.sub(r'^\{\d+', '{', p) for p in PLACEHOLDER.findall(text))


def build(code, draft, order):
    current = set(extract.extract())
    rule = language_table()[code]
    want = FORMS.get(rule, 3)
    out, seen, problems = {}, set(), []
    for n, line in enumerate(draft.splitlines(), 1):
        if not line.strip():
            continue
        parts = [part.strip() for part in line.split(SEPARATOR)]
        if not parts[0].isdigit() or int(parts[0]) >= len(order):
            problems.append(f'line {n}: bad number')
            continue
        idx = int(parts[0])
        key, forms = order[idx], parts[1:]
        seen.add(idx)
        if key not in current:
            continue  # a retired text
        counted = '|' in key and '{' in key
        if not counted and len(forms) != 1:
            problems.append(f'{idx}: one text expected, has {len(forms)}')
            continue
        if counted and len(forms) != want:
            problems.append(f'{idx}: needs {want} forms, has {len(forms)}')
            continue
        source = key.split('|')[0] if counted else key
        for form in forms:
            if shape(form) != shape(source):
                problems.append(f'{idx}: placeholders differ: {form!r} vs {source!r}')
        out[key] = forms if counted else forms[0]
    missing = [i for i, k in enumerate(order) if k in current and i not in seen]
    if missing:
        problems.append('missing: ' + ', '.join(f'{i} {order[i]!r}' for i in missing[:12]) +
                        (f' ... ({len(missing)} in all)' if len(missing) > 12 else ''))
    return out, problems


if __name__ == '__main__':
    if sys.argv[1] == '--resources':
        catalog_io.write_resource_list([c for c in language_table() if c != 'en'])
        sys.exit(0)
    code, draft_path = sys.argv[1], sys.argv[2]
    order = extract.extract()
    order = sorted(order)
    if '--order' in sys.argv:
        order = json.loads(Path(sys.argv[sys.argv.index('--order') + 1]).read_text(encoding='utf-8'))
    strings, problems = build(code, Path(draft_path).read_text(encoding='utf-8'), order)
    for p in problems:
        print('PROBLEM', p)
    catalog_io.write_catalog(code, strings)
    print(f'{code}: {len(strings)} texts written, {len(problems)} problems')
