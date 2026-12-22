# Shared helpers: finding and decoding the C++ string literals of the sources.
import re

_ESC = {'n': '\n', 't': '\t', 'r': '\r', '"': '"', "'": "'", '\\': '\\', '0': '\0'}
LITERAL = re.compile(r'(?<![A-Za-z0-9_])(L?)"((?:[^"\\\n]|\\.)*)"')


def decode(body):
    """The text a literal body stands for (escapes resolved)."""
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c != '\\':
            out.append(c)
            i += 1
            continue
        n = body[i + 1]
        if n == 'x':
            j = i + 2
            while j < len(body) and body[j] in '0123456789abcdefABCDEF':
                j += 1
            out.append(chr(int(body[i + 2:j], 16)))
            i = j
        elif n == 'u':
            out.append(chr(int(body[i + 2:i + 6], 16)))
            i += 6
        else:
            out.append(_ESC.get(n, n))
            i += 2
    return ''.join(out)


def sequences(text):
    """Yield (start, end, prefix, decoded) for every run of adjacent string literals.

    Adjacent literals (separated only by white space, as in `L"a " L"b"`) are one string."""
    spans = [(m.start(), m.end(), m.group(1), m.group(2)) for m in LITERAL.finditer(text)]
    i = 0
    while i < len(spans):
        start, end, prefix, body = spans[i]
        parts = [decode(body)]
        j = i + 1
        while j < len(spans) and text[end:spans[j][0]].strip() == '' and spans[j][2] == prefix:
            end = spans[j][1]
            parts.append(decode(spans[j][3]))
            j += 1
        yield start, end, prefix, ''.join(parts)
        i = j
