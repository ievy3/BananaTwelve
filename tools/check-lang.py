#!/usr/bin/env python3
"""Are the app's translations whole? python3 tools/check-lang.py
Every line the code shows (tr("...") and N_("...") in src/) must be in every assets/lang/*.tsv, and nothing else; {1}, {2},
the buttons' names and the spaces that set a hint's parts apart must be the same in both."""
import glob, os, re, sys
sys.stdout.reconfigure(encoding='utf-8')    # (Windows' own can't write them all)
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
lines = {}
for p in sorted(glob.glob('src/**/*.cpp', recursive=True)):
    for m in re.finditer(r'\b(?:tr|N_)\(("(?:[^"\\]|\\.)*")', open(p, encoding='utf-8').read()):
        lines[m[1][1:-1].replace('\\"', '"')] = None
if '--list' in sys.argv: print('\n'.join(lines)); sys.exit()
TOKEN = re.compile(r"\{[12]\}|(?<![A-Za-z0-9\u00C0-\u024F])(?:L/R|[ABXYLR])(?![A-Za-z0-9'\u00C0-\u024F])(?! [a-z])|\bStart(?=  )|https?://\S+|  ")    # (not the article a sentence begins with)
bad = 0
for p in sorted(glob.glob('assets/lang/*.tsv')):
    have = {}
    for n, l in enumerate(open(p, encoding='utf-8').read().split('\n'), 1):
        if not l or l[0] == '#': continue
        en, tab, to = l.partition('\t')
        why = 'no tab' if not tab else 'twice' if en in have else 'not in the code' if en not in lines else 'empty' if not to else None
        if not why and sorted(TOKEN.findall(en)) != sorted(TOKEN.findall(to)): why = f'{sorted(TOKEN.findall(en))} became {sorted(TOKEN.findall(to))}'
        if not why and (to != to.strip() or en.count('  ') != to.count('  ') or '\t' in to): why = 'the spaces differ'
        if why: print(f'{p}:{n}: {why}: {en!r} -> {to!r}'); bad += 1
        have[en] = to
    for en in lines:
        if en not in have: print(f'{p}: missing: {en!r}'); bad += 1
# are all their letters in the bold fonts? (tools/make-fonts.py picks them from these files)
try:
    from fontTools.ttLib import TTFont
    bold = {k: set(TTFont(f'assets/fonts/bold-{k}.otf').getBestCmap()) for k in ('kr', 'sc', 'tc') if os.path.exists(f'assets/fonts/bold-{k}.otf')}
    for p in sorted(glob.glob('assets/lang/*.tsv')):
        has = bold[{'zh-cn': 'sc', 'zh-hant': 'tc'}.get(os.path.basename(p)[:-4], 'kr')]
        lacks = sorted({c for l in open(p, encoding='utf-8') if l[0] != '#' for c in l.partition('\t')[2].strip() if ord(c) not in has})
        if lacks: print(f'{p}: not in the bold font, run tools/make-fonts.py: {"".join(lacks)}'); bad += 1
except ImportError: print('(no fontTools: the bold fonts were not looked at)')
print(len(lines), 'lines,', len(glob.glob('assets/lang/*.tsv')), 'languages,', bad, 'wrong')
sys.exit(bad > 0)
