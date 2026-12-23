# Sorts every string literal of the sources into user-visible text and code.
import os, re, sys, json
sys.path.insert(0, os.path.dirname(__file__))
from cxx_literals import sequences

FONTS = {'Segoe UI', 'Segoe UI Variable Text', 'Segoe UI Variable Display', 'Segoe Fluent Icons',
         'Segoe MDL2 Assets', 'Vaporwave Icons', 'Consolas', 'Alex Brush', 'Vaporwave',
         'Segoe UI Variable and Segoe Fluent Icons'}
CODE_EXACT = {
    'tracks', 'albums', 'artists', 'genres', 'playlists', 'favourites', 'fx', 'files', 'settings',
    'grid', 'list', 'controls', 'light', 'dark', 'open', 'rb', 'wb', 'EDIT', 'cover', 'folder',
    'front', 'album', 'albumart', 'albumartsmall', 'artwork', 'playlist-art', 'pl_', 'aporwave',
    'mp3', 'flac', 'wav', 'demo', 'click', 'software', 'GPU', 'gpu', 'render', 'layout', 'paint',
    'Present', 'version', 'id', 'name', 'path', 'title', 'at', 'size', 'key', 'bars', 'views',
    'xinput1_4.dll', 'XInputGetState', 'CommandLineToArgvW', 'TabTip.exe', 'm:ss.mmm', '#RRGGBB',
    'Ctrl+N', 'en-us', 'data', 'unknown', '<unknown>', 'Unknown', 'Other',
}
def is_code(t, path=''):
    s = re.sub(r'\{[^}]*\}', '', t)
    if not re.search(r'[A-Za-z]{2,}', s): return True
    if t in FONTS or t in CODE_EXACT: return True
    if t.startswith('--') or '\\' in t or re.search(r'%[-+0#]*\d*(\.\d+)?(l|ll)?[dsfuxXcg%]', t): return True
    if re.fullmatch(r'\.[A-Za-z0-9.\-]+', t): return True
    if re.fullmatch(r'[\w\-]+\.(json|tmp|txt|ttf|exe|dll|lib|broken|log)', t): return True
    shown = path.startswith('app/ui/') and t not in ('EDIT', 'FLAC', 'WAV', 'MP3', 'AAC', 'LAME', 'MIT')
    if re.fullmatch(r'[A-Z][A-Z0-9_ ]*', t.strip()) and not shown: return True
    if re.fullmatch(r'[a-z][A-Za-z0-9_]*', t): return True              # identifiers / json keys
    if re.fullmatch(r'[A-Za-z0-9_\-./: ]+\.lib', t): return True
    if re.fullmatch(r'[\w\-]+(\.[\w\-]+)+', t) or re.fullmatch(r'[\w\-.]+-', t): return True  # file names
    if re.fullmatch(r'[A-Z][a-z0-9]+([A-Z][A-Za-z0-9]*)+', t): return True            # PascalCase ids
    if re.fullmatch(r'[A-Za-z0-9]+_[A-Za-z0-9_]+', t): return True
    if t.startswith(('VW_', 'VAPORWAVE_', 'Vaporwave.', 'ms-settings')): return True
    if re.search(r'[a-z]+: |^[a-z]+(-[a-z]+)*:', t) and t[:1].islower(): return True  # log lines
    return False

def blank_comments(src):
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if c == '"':
            j = i + 1
            while j < n and src[j] != '"':
                j += 2 if src[j] == '\\' else 1
            out.append(src[i:j + 1]); i = j + 1
        elif c == "'":
            j = i + 1
            while j < n and src[j] != "'":
                j += 2 if src[j] == '\\' else 1
            out.append(src[i:j + 1]); i = j + 1
        elif src.startswith('//', i):
            j = src.find('\n', i); j = n if j < 0 else j
            out.append(' ' * (j - i)); i = j
        elif src.startswith('/*', i):
            j = src.find('*/', i); j = n if j < 0 else j + 2
            out.append(''.join(ch if ch == '\n' else ' ' for ch in src[i:j])); i = j
        else:
            out.append(c); i += 1
    return ''.join(out)

SKIP_CALLS = re.compile(r'\b(?:Log|Note|Trace|Check|assert|static_assert|throw|FindResource|GetProcAddress|'
                        r'LoadLibrary|RegisterClass|CreateWindow|swscanf_s|sscanf|fopen|_wfopen|wfopen|'
                        r'getenv|GetEnvironmentVariable|contains|find|value|at)\s*\(\s*$')

def classify(path, text):
    clean = blank_comments(text)
    res = []
    for start, end, prefix, dec in sequences(clean):
        before = clean[max(0, start - 60):start]
        after = clean[end:end + 20]
        kind = 'UI'
        if is_code(dec, path): kind = 'CODE'
        elif re.search(r'#\s*include\s*$', before): kind = 'CODE'
        elif SKIP_CALLS.search(before): kind = 'CODE'
        elif re.search(r'\[\s*$', before) and not before.rstrip().endswith('{'): kind = 'CODE'
        elif re.search(r'\+\s*$', before) or re.match(r'\s*\+', after): kind = 'FRAGMENT'
        elif dec != dec.strip() or dec.endswith((':', '"', '(')): kind = 'FRAGMENT'
        elif re.search(r'(?:std::format|std::vformat)\(\s*$', before): kind = 'FORMAT'
        elif re.search(r'\b(?:Tr|TrN|TrP|Fmt|TrNoop)\(\s*$', before): kind = 'DONE'
        line = text.count('\n', 0, start) + 1
        res.append((path, line, start, end, prefix, dec, kind))
    return res

def run(roots=('app', 'src')):
    out = []
    for r in roots:
        for dp, _, fs in os.walk(r):
            for f in fs:
                if f.endswith(('.cpp', '.h')):
                    p = os.path.join(dp, f).replace('\\', '/')
                    out += classify(p, open(p, newline='', encoding='utf-8', errors='replace').read())
    return out

if __name__ == '__main__':
    res = run()
    json.dump(res, open(sys.argv[1], 'w'))
    import collections
    c = collections.Counter((r[4] or 'narrow', r[6]) for r in res)
    for k, v in sorted(c.items()): print(k, v)
