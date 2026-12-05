#!/usr/bin/env python3
"""The English text of the port's menus (the debug menu, the pre-launch menu, the update, the save states), as the
code writes it, against the translation table (switch/port_text_table.inc): every line the menus show must have its
five translations. Prints what is missing (and what the table has that nothing uses, with -v).

    python3 tools/text/strings.py [-v]
"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

def literal_runs(src):
    """each run of adjacent C string literals, joined, with its offset"""
    out = []
    i = 0
    pat = re.compile(r'"((?:[^"\\]|\\.)*)"')
    while True:
        m = pat.search(src, i)
        if not m:
            break
        parts = [m.group(1)]
        start = m.start()
        j = m.end()
        while True:
            n = re.match(r'\s*"((?:[^"\\]|\\.)*)"', src[j:])
            if not n:
                break
            parts.append(n.group(1))
            j += n.end()
        out.append((start, ''.join(parts), j))
        i = j
    return out

def unescape(s):
    return re.sub(r'\\(.)', lambda m: m.group(1), s)

# the messages put together from pieces: their templates (port_text's Message() finds the pieces)
TEMPLATES = [
    'Auto (%s)', '%s, %s',
    'Your copy of the game has no %s voices: Voices on Auto speaks %s.',
    'Not on your copy (it has %s): they will be %s.',
    'Version %s is out (%s). A downloads it from its GitHub release and installs it; your saves and settings stay.',
    '%s: A to install', 'Up to date (%s)', 'This is the newest version: %s.', 'Downloading %s',
    'Downloading %s from GitHub.', "Downloading %s from GitHub and unlocking it with your game's default.xbe.",
    'GitHub could not be asked: %s.', 'The update stopped: %s. Nothing was changed.', 'Could not write %s.',
    '%s installed: A to restart',
    '%s is installed. A quits the port and starts the new version: what you played since your last save is lost, as '
    'when you quit. The old version is kept as SpiderMan2Xbox.nro.old.',
    'could not find %s (is the Switch online?)', 'could not connect to %s', "the Switch's TLS could not start (%s)",
    "no secure connection to %s (%s): is the console's date right?", 'about 34 MB',
    '%u: empty', '%u: unusable',
]
# what reads the same in every language
SAME = re.compile(r'^(?:x[\d.]+|%[.\d]*[uf] MHz|%u / %u|%u: %s|[\d.,]+ ?(?:MHz|%|p)?|HUD|HD|E3|2004 PSP|deko3d|OpenGL|CPU|FPS|Original|Remaster|Auto|English|Español|Français|Deutsch|Italiano|Português|Overclock|1080p|480p|720p)$')

def keys():
    found = {}
    def add(k, where):
        k = unescape(k)
        if k and any(c.isalpha() for c in k) and not SAME.match(k):
            found.setdefault(k, where)
    # the pre-launch menu: T("en", "es"), its first
    src = open(os.path.join(ROOT, 'switch', 'launcher.cpp')).read()
    for m in re.finditer(r'\bT\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+),', src):
        add(''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))), 'launcher')
    for arr in re.finditer(r'static const char\* k(?:Tab|Head)En\[kTabs\] = \{([^}]*)\}', src):
        for k in re.findall(r'"([^"]*)"', arr.group(1)):
            add(k, 'launcher tabs')
    # its Remaster page's functions: name, help and what off does, each in English then Spanish
    for en, es in function_pairs(src):
        add(en, 'launcher functions')
    # the debug menu: what Build() and the drawing put on screen (pieces joined with + are its templates', below)
    src = open(os.path.join(ROOT, 'switch', 'menu.cpp')).read()
    skip = ('LOGI', 'LOGW', 'strftime', '#include', 'c.Text(kPanelW')
    for start, text, end in literal_runs(src):
        line = src[src.rfind('\n', 0, start) + 1:src.find('\n', start)]
        before, after = src[:start].rstrip(), src[end:].lstrip()
        if before.endswith('+') or after.startswith('+') or (before.endswith('std::string(') and after[1:].lstrip().startswith('+')):
            continue
        if any(s in line for s in skip) or text in ('ZL + ZR + -', '*', '<', '>', '\\x1E', '\\x1F') or 'lines.push_back(b)' in src[end:end + 200].split('\n')[1]:
            continue
        add(text, 'menu')
    for t in TEMPLATES:
        add(t, 'template')
    # the controls page on the pause screen: every literal but the keys' own (L3, +, the plain font's arrows)
    src = open(os.path.join(ROOT, 'switch', 'controls_page.cpp')).read()
    for start, text, end in literal_runs(src):
        line = src[src.rfind('\n', 0, start) + 1:src.find('\n', start)]
        if '#include' in line or text in ('L3', 'R3', '+', '/', '- ', ' ', 'A', 'B', 'X', 'Y', 'ZR', 'ZL', 'L', 'R', '-', '- / ', '  ') or text.startswith('\\x'):
            continue
        add(text, 'controls page')
    # the update's row and help (Set(state, row, help) and the network's errors)
    src = open(os.path.join(ROOT, 'switch', 'update.cpp')).read()
    for start, text, end in literal_runs(src):
        line = src[src.rfind('\n', 0, start) + 1:src.find('\n', start)]
        before, after = src[:start].rstrip(), src[end:].lstrip()
        if before.endswith('+') or after.startswith('+') or (before.endswith('std::string(') and after[1:].lstrip().startswith('+')):
            continue
        if 'Set(' in line or 'error = ' in line or src[max(0, start - 200):start].rstrip().endswith('Set(State::Failed,'):
            add(text, 'update')
    return found

def function_pairs(src):
    """the Remaster page's table (kFunctions in launcher.cpp): its English and Spanish texts, in pairs"""
    at = src.find('const Function kFunctions[] = {')
    if at < 0:
        return []
    block = src[at:src.index('};', at)]
    out = []
    for entry in re.finditer(r'\{kFn\w+,((?:\s*(?:"(?:[^"\\]|\\.)*"\s*)+,?){6})\}', block):
        texts = [unescape(t) for _, t, _ in literal_runs(entry.group(1))]
        assert len(texts) == 6, texts
        out += [(texts[0], texts[1]), (texts[2], texts[3]), (texts[4], texts[5])]
    return out

def launcher_spanish():
    """the pre-launch menu's own Spanish for each of its English texts"""
    src = open(os.path.join(ROOT, 'switch', 'launcher.cpp')).read()
    out = {}
    for m in re.finditer(r'\bT\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+),\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\)', src):
        en = unescape(''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))))
        es = unescape(''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(2))))
        out[en] = es
    for a, b in function_pairs(src):
        out.setdefault(a, b)
    en = re.search(r'k(Tab)En\[kTabs\] = \{([^}]*)\}', src).group(2)
    es = re.search(r'k(Tab)Es\[kTabs\] = \{([^}]*)\}', src).group(2)
    for a, b in zip(re.findall(r'"([^"]*)"', en), re.findall(r'"([^"]*)"', es)):
        out.setdefault(a, b)
    return out

def table():
    path = os.path.join(ROOT, 'switch', 'port_text_table.inc')
    if not os.path.exists(path):
        return {}
    src = open(path).read()
    t = {}
    for m in re.finditer(r'\{\s*("(?:[^"\\]|\\.)*")\s*,\s*\{((?:\s*(?:"(?:[^"\\]|\\.)*"\s*)+,?)+)\}\s*\}', src):
        en = unescape(m.group(1)[1:-1])
        langs = re.findall(r'((?:"(?:[^"\\]|\\.)*"\s*)+)', m.group(2))
        t[en] = [unescape(''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', l))) for l in langs]
    return t

if __name__ == '__main__':
    k = keys()
    t = table()
    missing = [x for x in k if x not in t or len(t[x]) < 5 or not all(t[x])]
    for x in missing:
        print('missing (%s): %s' % (k[x], x))
    if '-v' in sys.argv:
        for x in t:
            if x not in k:
                print('unused: %s' % x)
    print('%d texts, %d in the table, %d missing' % (len(k), len(t), len(missing)))
