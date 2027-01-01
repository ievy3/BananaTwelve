#!/usr/bin/env python3
"""The logo, drawn by code: the chief monkey in front of the board of twelve cells, a banana peel at its feet. On Windows, with
Pillow and Edge or Chrome:   python tools/make-logo.py
It writes the pictures BananaOS shows (packaging/tile.png and packaging/store/icon.png), the app's own (assets/logo/*.png) and
the vector file (packaging/logo/logo.svg). The monkey and the peel are the pieces of tools/make-art.py: run this again after
changing those. Only needed again then: the pictures are kept in the project."""
import importlib.util, os, pathlib, sys
sys.dont_write_bytecode = True
root = pathlib.Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('art', root / 'tools/make-art.py')
art = importlib.util.module_from_spec(spec)
spec.loader.exec_module(art)

# The colours: a plum night, and the banana's yellow
FRAME = '#2b1446'    # the board between its cells
CELL, CELL_D = '#8350bd', '#5f3593'    # the cells, two in turn, each with the shade at its foot
DUSK, DUSK_D = '#5b3090', '#432169'
LIT, LIT_D = '#ffd23f', '#e0931a'    # the cell the chief has come from
SHADOW = '#1a0830'
RIM = '#fff3cf'    # round the chief and the peel: their own outline is as dark as the night

SIDE, ROUND = 512, 113    # the corner is the sister apps': .22 of the side
def box(x, y, w, h, r, c): return f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{r}" fill="{c}"/>'

# The board from above, 3 by 4. edge: the frame's width. foot: how deep a cell's shade is
def board(edge, gap, foot, r, lit=9):
    w, h = (SIDE - 2 * edge - 2 * gap) / 3, (SIDE - 2 * edge - 3 * gap) / 4
    cells = ''
    for i in range(12):
        x, y = edge + i % 3 * (w + gap), edge + i // 3 * (h + gap)
        top, under = (LIT, LIT_D) if i == lit else (DUSK, DUSK_D) if (i % 3 + i // 3) % 2 else (CELL, CELL_D)
        cells += box(x, y, w, h, r, under) + box(x, y, w, h - foot, r, top)
    return (box(0, 0, SIDE, SIDE, ROUND, FRAME)
        + art.clip(box(edge, edge, SIDE - 2 * edge, SIDE - 2 * edge, ROUND - edge, '#000'), cells))

# A piece with a rim behind it: its outlined shapes once more, fatter and in one colour. (What lies inside them isn't wanted.)
# And its shadow on the board behind that.
def rimmed(draw, w, down):
    kept = art.part, art.fill, art.line, art.clip
    art.part = lambda s, *_, **__: s
    art.fill = art.line = art.clip = lambda *_, **__: ''
    shape = draw()
    art.part, art.fill, art.line, art.clip = kept
    behind = lambda c: f'<g fill="{c}" stroke="{c}" stroke-width="{w}">{shape}</g>'
    return f'<g transform="translate(0 {down})" opacity=".5">{behind(SHADOW)}</g>' + behind(RIM) + draw()

def at(s, x, y, k, turn=0): return f'<g transform="translate({x} {y}) rotate({turn}) scale({k}) translate(-100 -100)">{s}</g>'

# The chief for 32 pixels: one of them is 8 units here. Only what's two pixels or more, set on whole ones
def small():
    crown = art.p('M60 70 50 28 78 48 100 10 122 48 150 28 140 70Q100 80 60 70z')
    return (art.monkey(art.FUR, art.FUR_D, art.FUR) + art.fill(art.e(76, 109, 9, 13) + art.e(124, 109, 9, 13), art.INK)
        + art.fill(art.p('M76 133H124Q122 157 100 157T76 133z'), '#7c2a20') + art.fill(art.e(100, 153, 12, 6), art.RED)
        + art.part(crown, art.GOLD, art.fill(art.p('M50 62H150V90H50z'), art.GOLD_D)))

def logo():
    return (board(28, 12, 12, 16)
        + at(rimmed(art.chief, 34, 10), 252, 276, 1.76) + at(rimmed(art.peel, 38, 10), 398, 406, .92, 8))

def icon(): return board(26, 20, 0, 10) + at(rimmed(small, 32, 0), 256, 276, 2.15)

def svg(s, px=None, size=1.0):
    """size: how much of the picture's width it takes, the rest left clear around it."""
    whole = SIDE / size
    o = (SIDE - whole) / 2
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{o:g} {o:g} {whole:g} {whole:g}"' + (f' width="{px}" height="{px}"' if px else '')
        + f' stroke-linecap="round" stroke-linejoin="round">{s}</svg>')

if __name__ == '__main__':
    jobs = [(f'assets/logo/{px}.png', svg(logo(), px), px) for px in (96, 140, 154, 224)]
    jobs.append(('packaging/tile.png', svg(logo(), 256, .72), 256))    # (as the sister apps': clear space all round)
    jobs.append(('packaging/store/icon.png', svg(icon(), 32, 30 / 32), 32))
    for (name, _, px), img in zip(jobs, art.shoot([([s], px, 1) for _, s, px in jobs])):
        if img.size != (px, px) or not img.getchannel('A').getbbox(): sys.exit(f'{name} came out wrong')
        os.makedirs((root / name).parent, exist_ok=True)
        img.save(root / name, optimize=True)
        print(name, img.size, (root / name).stat().st_size, 'bytes')
    os.makedirs(root / 'packaging/logo', exist_ok=True)
    (root / 'packaging/logo/logo.svg').write_text(svg(logo()) + '\n', encoding='utf8', newline='\n')
