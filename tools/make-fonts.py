#!/usr/bin/env python3
"""Cuts the bold letters the app's own words are written in out of Noto Sans CJK Bold (20 MB, OFL): assets/fonts/bold-<kr|sc|tc>.otf.
On Windows, with fontTools:   python tools/make-fonts.py <NotoSansCJK-Bold.ttc>      (tools/setup-build.sh has it in ENV_DIR/fonts)
Needed again when a translation has a letter it didn't have before: tools/check-lang.py says so. What a font lacks is drawn from the
regular one, made bold by SDL_ttf."""
import glob, pathlib, sys
from fontTools import subset
from fontTools.ttLib import TTCollection
root = pathlib.Path(__file__).resolve().parent.parent
plain = set(range(0x20, 0x7F)) | set(range(0xA0, 0x180)) | set(range(0x400, 0x460)) | set(range(0x2010, 0x2040)) | {0x2212, 0x20AC, 0xBD}
# the 2350 syllables Korean is written with, whatever is translated next
hangul = {ord(bytes((a, b)).decode('euc-kr')) for a in range(0xB0, 0xC9) for b in range(0xA1, 0xFF)}
def used(code): return {ord(c) for c in (root / f'assets/lang/{code}.tsv').read_text(encoding='utf8') if ord(c) > 0x2E7F} if (root / f'assets/lang/{code}.tsv').exists() else set()
chars = {'kr': plain | hangul | used('ko'), 'sc': plain | used('zh-cn'), 'tc': plain | used('zh-hant')}
fonts = TTCollection(sys.argv[1]).fonts
for (name, want), index in zip(chars.items(), (1, 2, 3)):    # (the .ttc's order: Japan, Korea, China, Taiwan, Hong Kong)
    o = subset.Options()
    o.layout_features = ['kern']
    o.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
    o.notdef_outline = True
    s = subset.Subsetter(o)
    s.populate(unicodes=want)
    f = fonts[index]
    s.subset(f)
    out = root / f'assets/fonts/bold-{name}.otf'
    f.save(out)
    print(out.name, len(want), 'letters,', out.stat().st_size, 'bytes')
