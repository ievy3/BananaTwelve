#!/usr/bin/env python3
"""Draws assets/pieces/<px>.png (the pieces and the peel, 3 to a row) and assets/faces/<px>.png (the computer's five levels, in
one row), all in code. On Windows, with Pillow and Edge or Chrome:   python tools/make-art.py
Only needed again when a drawing here changes: the pictures are kept in the project."""
import io, os, pathlib, subprocess, sys, tempfile
from PIL import Image
root = pathlib.Path(__file__).resolve().parent.parent
browser = next((p for p in (r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe', r'C:\Program Files\Google\Chrome\Application\chrome.exe') if os.path.exists(p)), None)
if not browser: sys.exit('needs Edge or Chrome')

# The colours: one flat, one shade (_D) and one light (_L) of each
INK = '#3b2413'
FUR, FUR_D, FUR_L = '#b06a35', '#8c4d22', '#cf8a4f'
SKIN, SKIN_D = '#ffe0b5', '#f3bd86'
GOLD, GOLD_D, GOLD_L = '#ffc928', '#ef9413', '#fff2a6'
PINE, PINE_D, PINE_L = '#ffbe2e', '#ee8a1c', '#ffe27a'
LEAF, LEAF_D, LEAF_L = '#5cba47', '#2f8a3c', '#a5e06a'
COCO, COCO_D, COCO_L = '#a5673c', '#7d4727', '#c98d5c'
FLESH, MILK = '#fffaf0', '#cfeef2'
GREEN, GREEN_D, GREEN_L = '#a9d94b', '#76b22f', '#e2f79a'
HONEY, HONEY_D, HONEY_L = '#f5a62a', '#d3741a', '#ffdc7d'
SPOT, AMBER = '#8f4a17', '#c65a10'
PEEL, PEEL_D, PEEL_L = '#ffdd3c', '#f0ab17', '#fff6c4'
BLUSH, RED, TONGUE = '#ff8a76', '#e5484d', '#ff8b94'

# Shapes without a colour of their own, on 200x200
def e(x, y, rx, ry=None, turn=0): return f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry or rx}"' + (f' transform="rotate({turn} {x} {y})"/>' if turn else '/>')
def p(d): return f'<path d="{d}"/>'
def turn(a, s, x=100, y=100): return f'<g transform="rotate({a} {x} {y})">{s}</g>'
def fill(s, c, o=1): return f'<g fill="{c}"' + (f' opacity="{o}"' if o < 1 else '') + f'>{s}</g>'
def line(d, w=6, c=INK): return f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}"/>'
ids = 0
def clip(s, over):
    global ids
    ids += 1
    return f'<clipPath id="c{ids}">{s}</clipPath><g clip-path="url(#c{ids})">{over}</g>'
def part(s, c, over='', w=16): return f'<g fill="{INK}" stroke="{INK}" stroke-width="{w}">{s}</g>' + fill(s, c) + (clip(s, over) if over else '')
def eye(x, y, rx=8, ry=10.5): return fill(e(x, y, rx, ry), INK) + fill(e(x - rx * .28, y - ry * .38, rx * .42), '#fff')
def blush(x1, x2, y, rx=9, ry=6): return fill(e(x1, y, rx, ry) + e(x2, y, rx, ry), BLUSH, .75)
def glint(x, y, r): return part(p(f'M{x} {y - r}Q{x + r * .18} {y - r * .18} {x + r} {y}Q{x + r * .18} {y + r * .18} {x} {y + r}Q{x - r * .18} {y + r * .18} {x - r} {y}Q{x - r * .18} {y - r * .18} {x} {y - r}z'), '#fffbe0', w=9)

# A monkey's head: ears, head and the bare face, for all of them. head: another outline than the round one
def monkey(fur, dark, light, skin=SKIN, skinDark=SKIN_D, ear=22, earX=61, earY=112, head=None):
    head = head or e(100, 116, 63, 57)
    l, r = 100 - earX, 100 + earX
    return (part(e(l, earY, ear) + e(r, earY, ear), fur) + fill(e(l, earY, ear * .55) + e(r, earY, ear * .55), skinDark)
        + part(head, fur, fill(p('M0 120Q20 176 100 176T200 120V220H0z'), dark) + fill(e(72, 74, 17, 8, -28), light))
        + fill(e(79, 108, 26, 28) + e(121, 108, 26, 28) + e(100, 134, 46, 31), skin)
        + clip(e(100, 134, 46, 31), fill(p('M40 140Q60 160 100 160T160 140V200H40z'), skinDark)))
def nose(y=125): return fill(e(100, y, 7, 4.500), INK)

def chief():
    crown = p('M62 68 54 26 79 45 100 12 121 45 146 26 138 68Q100 78 62 68z')
    balls = e(54, 25, 7) + e(100, 11, 8) + e(146, 25, 7)
    return (monkey(FUR, FUR_D, FUR_L) + blush(60, 140, 127) + eye(80, 109) + eye(120, 109) + line('M70 91Q78 86 86 90M130 91Q122 86 114 90', 5) + nose()
        + fill(p('M80 136Q100 142 120 136Q118 158 100 158T80 136z'), '#7c2a20') + clip(p('M80 136Q100 142 120 136Q118 158 100 158T80 136z'), fill(e(100, 158, 13, 9), TONGUE)) + line('M80 136Q100 142 120 136Q118 158 100 158T80 136z', 5)
        + part(crown + balls, GOLD, fill(p('M50 58Q100 72 150 58V90H50z'), GOLD_D) + fill(p('M68 54 64 42 76 50z') + e(97, 9, 3), GOLD_L)) + fill(e(100, 53, 8, 9), RED) + fill(e(97, 50, 2.600), '#fff'))

def pineapple():
    leaf = 'M100 84C80 62 82 28 100 6C118 28 120 62 100 84z'
    leaves = turn(-62, p(leaf), 100, 88) + turn(62, p(leaf), 100, 88) + turn(-32, p(leaf), 100, 86) + turn(32, p(leaf), 100, 86)
    body = p('M100 70C142 70 158 98 158 132C158 168 134 192 100 192S42 168 42 132C42 98 58 70 100 70z')
    net = ''.join(f'M{x} 60L{x + 140} 200M{x + 140} 60L{x} 200' for x in range(-112, 200, 28))
    return (part(leaves, LEAF_D) + turn(-62, line('M100 70V34', 5, LEAF), 100, 88) + turn(62, line('M100 70V34', 5, LEAF), 100, 88) + part(p(leaf), LEAF, fill(p('M100 84C118 62 118 28 100 6z'), LEAF_D) + line('M94 30Q90 44 92 58', 5, LEAF_L))
        + part(body, PINE, line(net, 5, PINE_D) + fill(e(100, 136, 43, 27), PINE) + fill(p('M30 140Q48 184 100 184T170 140V210H30z'), PINE_D, .55) + fill(e(66, 98, 12, 7, -40), PINE_L))
        + blush(66, 134, 145) + eye(80, 131) + eye(120, 131) + line('M90 144Q100 155 110 144', 5.500))

def coconut():
    body = e(100, 104, 82)
    hair = ''.join(f'M{x} {y}l{dx} {dy}' for x, y, dx, dy in ((34, 92, 2, 16), (48, 152, 9, 11), (163, 90, -1, 17), (152, 150, -8, 12), (100, 172, 0, 9), (72, 166, 5, 9), (128, 166, -5, 9), (30, 120, 3, 12), (170, 120, -3, 12)))
    return (part(body, COCO, fill(p('M10 110Q30 172 100 172T190 110V200H10z'), COCO_D) + line(hair, 5, COCO_D) + line('M42 84Q36 96 38 108', 7, COCO_L))
        + part(e(100, 52, 62, 27), FLESH, w=13) + fill(e(100, 55, 46, 17), '#e9dcc4') + clip(e(100, 55, 46, 17), fill(e(100, 61, 44, 16), MILK)) + line('M74 60Q82 65 92 66', 4, '#fff')
        + blush(58, 142, 131, 11, 7) + eye(76, 115, 9, 11.500) + eye(124, 115, 9, 11.500) + fill(e(100, 132, 7, 8), INK) + fill(e(100, 135, 4, 4), TONGUE))

BANANA = 'M113 22 137 16 143 42C136 62 135 88 142 108C148 126 158 140 172 152Q182 163 170 171C132 194 82 180 60 140C40 102 58 62 110 44z'
def green_banana():
    return (part(p(BANANA), GREEN, fill(p('M113 22 137 16 145 47Q128 54 106 48z'), LEAF_D) + fill(p('M40 96Q52 150 106 166T190 158V200H40z'), GREEN_D) + line('M70 98Q74 78 92 66', 8, GREEN_L) + fill(e(176, 164, 15, 12), SPOT))
        + turn(9, blush(70, 128, 125, 12, 8) + eye(83, 109, 8, 10.500) + eye(117, 109, 8, 10.500) + line('M93 123Q96.500 128 100 124T107 123', 4.500) + line('M74 95Q79 89 86 90M126 95Q121 89 114 90', 4.500), 98, 112))

def honey_banana():
    spots = e(66, 88, 6, 4, 50) + e(60, 128, 5, 7) + e(86, 164, 7, 4, 30) + e(126, 166, 8, 5) + e(146, 152, 4) + e(122, 74, 4, 5) + e(108, 158, 3.500)
    drip = 'M108 20 140 12 150 54Q145 58 140 54T130 60V70Q125 78 120 70V62Q113 56 108 64V84Q101 93 94 84V72Q89 66 84 72T72 72L96 40z'
    return ('<g transform="matrix(-1 0 0 1 200 0)">' + part(p(BANANA), HONEY, fill(p('M40 96Q52 150 106 166T190 158V200H40z'), HONEY_D) + fill(p(drip), AMBER) + line('M92 62Q98 56 108 52', 6, HONEY_L) + fill(spots, SPOT) + fill(e(176, 164, 15, 12), INK)) + fill(p('M113 22 137 16 139 32 114 38z'), SPOT) + '</g>'
        + turn(-9, blush(74, 130, 127, 10, 7) + eye(83, 112, 7.500, 10) + eye(117, 112, 7.500, 10) + fill(p('M90 122Q100 126 110 122Q109 137 100 137T90 122z'), '#7c2a20'), 102, 112)
        + glint(40, 58, 20) + glint(166, 104, 13) + glint(30, 116, 10))

def peel():
    # a flap points up from the middle; its right edge has turned over and shows the pale inside
    flap = 'M86 104C70 84 62 58 76 36C84 22 96 14 108 4C114 0 122 6 119 14C116 24 124 34 128 48C134 70 124 90 114 104z'
    inside = 'M119 8C106 28 98 46 102 66C104 80 110 92 114 104L150 100V0z'
    def one(a, s=1):
        d = part(p(flap), PEEL, fill(p('M60 30C74 60 82 84 96 106H50z'), PEEL_D) + fill(p(inside), PEEL_L) + line('M117 12C106 28 98 46 102 66C104 80 110 92 114 104', 5, INK) + line('M84 48Q80 62 86 76', 6, '#fff3a0') + fill(e(112, 5, 15, 13), SPOT))
        return f'<g transform="translate(100 100) scale({s}) rotate({a}) translate(-100 -100)">{d}</g>'
    return ('<g transform="translate(0 14) scale(1 .86)">' + one(-52, .96) + one(48, .96) + one(146) + one(-132)
        + fill(e(100, 100, 25, 24), PEEL) + line('M84 116Q100 126 116 116', 5, PEEL_D) + '</g>'
        + part(p('M88 104C90 92 88 82 84 70Q98 60 112 68C110 82 112 92 114 104Q100 112 88 104z'), PEEL, fill(p('M100 60H120V112H104z'), PEEL_D) + fill(p('M76 60H120V80Q98 88 76 80z'), LEAF), w=12) + fill(e(98, 70, 11, 5), SPOT))

def baby():
    curl = 'M100 62C94 40 112 22 122 34C129 44 114 52 110 42'
    return (line(curl, 24) + monkey('#eeb25e', '#cf8636', '#ffd795', '#ffeccf', '#f9cfa0', 25, 62, 120) + line(curl, 9, '#eeb25e')
        + blush(60, 140, 130, 11, 7) + eye(76, 113, 11, 14) + eye(124, 113, 11, 14) + line('M68 92Q74 88 80 91M132 92Q126 88 120 91', 4.500)
        + part(e(100, 144, 25, 16), '#6cc7ee', fill(p('M60 146H140V170H60z'), '#3b9dd0'), 12) + line('M88 150A13 13 0 1 0 112 150', 15) + line('M88 150A13 13 0 1 0 112 150', 6, '#ffd24a') + part(e(100, 143, 9, 7), '#ffe9a8', w=8))

def rascal():
    grin = p('M68 131Q100 142 132 129Q130 160 102 161Q74 160 68 131z')
    return (monkey('#e2672f', '#b94620', '#ff9a5c') + blush(58, 142, 125) + eye(80, 107) + line('M111 109Q121 99 131 108', 7) + line('M68 90 88 94M132 88 112 91', 6) + nose(122)
        + fill(grin, '#7c2a20') + clip(grin, fill(p('M60 126H140V139Q100 148 60 138z'), '#fff')) + line('M68 131Q100 142 132 129Q130 160 102 161Q74 160 68 131z', 5.500)
        + part(p('M98 149Q113 143 124 149V166Q122 178 111 178T98 166z'), TONGUE, w=10) + line('M111 152V164', 4, RED)
        + part(p('M128 60C156 40 196 48 204 66Q206 78 192 80C172 82 156 80 140 84z'), '#157a86')
        + part(p('M38 86C34 42 66 20 100 20S160 42 156 80Q100 62 38 86z'), '#27b0b0', fill(p('M118 10Q142 46 134 90H180V10z'), '#157a86') + line('M60 52Q68 40 82 35', 7, '#8be8dd')) + part(e(100, 20, 8, 6), '#ffd24a', w=11))

def forest():
    head = p('M100 54C132 54 154 72 160 100L172 116 163 124 172 140 158 145 158 162 138 160Q122 174 100 174T62 160L42 162 42 145 28 140 37 124 28 116 40 100C46 72 68 54 100 54z')
    leaf = 'M100 78C80 62 80 36 100 14C120 36 120 62 100 78z'
    def one(a, x, y, s, c, d): return f'<g transform="translate({x} {y}) rotate({a}) scale({s}) translate(-100 -78)">' + part(p(leaf), c, fill(p('M100 90V0H140V90z'), d), 14 / s) + line('M100 70V36', 5, LEAF_L) + '</g>'
    # a vine round the brow, its leaves lying along it, and a sprout on top
    return (monkey('#8f6a3c', '#6c4a27', '#b8925a', '#f9d9a6', '#e8b677', 21, 66, 104, head) + blush(60, 140, 130) + eye(80, 113) + eye(120, 113) + line('M71 97Q79 93 87 97M129 97Q121 93 113 97', 5) + nose(128)
        + line('M84 142Q100 155 116 142', 6)
        + line('M100 72C100 58 98 50 100 40', 18) + one(-62, 97, 46, .92, LEAF, LEAF_D) + one(50, 103, 46, 1, '#7fd054', LEAF) + line('M100 72C100 58 98 50 100 42', 7, LEAF_D)
        + line('M42 90Q100 62 158 90', 17) + line('M42 90Q100 62 158 90', 6, LEAF_D)
        + one(-112, 62, 84, .62, LEAF, LEAF_D) + one(112, 138, 84, .62, LEAF, LEAF_D) + one(-100, 93, 77, .62, '#7fd054', LEAF) + one(100, 107, 77, .62, '#7fd054', LEAF)
        + part(e(100, 76, 9), RED, w=10) + fill(e(97, 73, 2.800), '#fff'))

def chimp():
    head = p('M100 46C112 46 118 40 130 38Q128 48 136 54C156 66 164 90 162 118C160 154 134 178 100 178S40 154 38 118C36 90 44 66 64 54Q72 48 70 38C82 40 88 46 100 46z')
    lens = e(74, 108, 24) + e(126, 108, 24)
    return (monkey('#6d7ba3', '#4d587d', '#9eadd2', '#ffd9b4', '#eeb389', 29, 66, 108, head) + fill(e(100, 145, 42, 25), '#ffe9cf') + fill(lens, '#eafaff') + eye(77, 110, 8, 10) + eye(123, 110, 8, 10)
        + line('M60 100 68 92M112 100 120 92', 5, '#fff') + line('M50 108a24 24 0 1 0 48 0a24 24 0 1 0 -48 0M102 108a24 24 0 1 0 48 0a24 24 0 1 0 -48 0', 15) + line('M50 108a24 24 0 1 0 48 0a24 24 0 1 0 -48 0M102 108a24 24 0 1 0 48 0a24 24 0 1 0 -48 0', 6, '#ff6b5e')
        + line('M62 76Q72 70 82 75M138 72Q128 66 118 72', 6) + fill(e(94, 138, 3.500, 3) + e(106, 138, 3.500, 3), INK) + line('M80 150Q102 164 122 146', 6))

def doctor():
    must = p('M100 137C90 126 70 128 62 140Q56 148 44 143C48 160 84 164 100 148C116 164 152 160 156 143Q144 148 138 140C130 128 110 126 100 137z')
    return (part(p('M26 200C28 170 56 158 100 158S172 170 174 200z'), '#eef6ff', fill(p('M62 150 86 210H114L138 150z'), '#8fb6dc') + line('M66 160 88 204M134 160 112 204', 6))
        + monkey('#e9e2dc', '#bcb1b3', '#fff', '#ffd9b4', '#eeb389', 21, 62, 112)
        + blush(62, 138, 126, 8, 5) + eye(80, 108, 7.500, 9.500) + line('M64 92Q76 82 88 91', 7, '#8b7f86') + line('M108 85Q122 76 136 86', 7, '#8b7f86')
        + fill(e(122, 109, 20), '#eafaff') + eye(122, 109, 7.500, 9.500) + line('M102 109a20 20 0 1 0 40 0a20 20 0 1 0 -40 0', 13) + line('M102 109a20 20 0 1 0 40 0a20 20 0 1 0 -40 0', 5.500, GOLD)
        + line('M140 118Q164 140 152 180', 11) + line('M140 118Q164 140 152 180', 4.500, GOLD) + nose(127) + part(must, '#8c5a3a', fill(p('M40 148Q70 162 100 146T160 148V170H40z'), '#6a3f26'), 11)
        + part(p('M100 184 78 172V196zM100 184 122 172V196z') + e(100, 184, 6), RED, w=10)
        + part(p('M52 48H148V80Q100 62 52 80z'), '#4340a0') + part(p('M100 4 190 36 100 66 10 36z'), '#6663d8', line('M34 35 100 12', 6, '#a5a3ff'))
        + line('M100 36Q150 36 172 44V66', 11) + line('M100 36Q150 36 172 44V66', 4.500, GOLD) + part(p('M168 62 177 62C176 76 182 86 190 92C178 102 160 90 168 62z'), PEEL, w=10))

PIECES = (chief, pineapple, coconut, green_banana, honey_banana, peel)
FACES = (baby, rascal, forest, chimp, doctor)
SHEETS = (('pieces', PIECES, 3, (36, 58, 64, 100, 102, 150, 160, 240)), ('faces', FACES, 5, (64, 103, 154, 246)))
FILL = .84    # of its cell

# One picture of all the sheets, one below the other: starting the browser is what takes time
def shoot(sheets):    # [(svgs, px, row)]
    size = [(px * row, (len(svgs) + row - 1) // row * px) for svgs, px, row in sheets]
    wide, high = max(600, max(w for w, _ in size)), sum(h for _, h in size)
    body = ''.join(f'<div style="width:{w}px;height:{h}px">{"".join(svgs)}</div>' for (svgs, _, _), (w, h) in zip(sheets, size))
    for tries in range(4):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            page, shot = pathlib.Path(d) / 'p.html', pathlib.Path(d) / 'p.png'
            page.write_text(f'<!DOCTYPE html><meta charset="utf8"><style>*{{margin:0}}div{{display:flex;flex-wrap:wrap}}svg{{flex:none;display:block;stroke-linecap:round;stroke-linejoin:round}}</style>{body}', encoding='utf8')
            try:
                subprocess.run([browser, '--headless=new', '--disable-gpu', '--no-first-run', f'--user-data-dir={d}/profile', '--hide-scrollbars', '--force-device-scale-factor=1',
                    '--default-background-color=00000000', f'--window-size={wide},{high + 200}', f'--screenshot={shot}', page.as_uri()], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=20)
            except subprocess.TimeoutExpired: pass    # (it hangs at times, mostly with the picture already taken)
            if not shot.exists(): continue
            img = Image.open(io.BytesIO(shot.read_bytes())).convert('RGBA')
        if img.width < wide or img.height < high: sys.exit(f'the browser made only {img.size}')
        out, y = [], 0
        for w, h in size:
            out.append(img.crop((0, y, w, y + h)))
            y += h
        return out
    sys.exit('the browser gave no picture')

# how each has to be moved and scaled to fill its cell just so: seen in a first, roomy picture (300 units wide)
def boxes(img, n, px):
    a, out = img.getchannel('A').point(lambda a: 255 if a > 40 else 0), []
    for i in range(n):
        x0, y0, x1, y1 = (v * 300 / px - 50 for v in a.crop((i * px, 0, i * px + px, px)).getbbox())
        side = max(x1 - x0, y1 - y0) / FILL
        out.append(f'{(x0 + x1 - side) / 2:.2f} {(y0 + y1 - side) / 2:.2f} {side:.2f} {side:.2f}')
    return out

def drawn(draws, views, px): return [f'<svg viewBox="{v}" width="{px}" height="{px}">{f()}</svg>' for f, v in zip(draws, views)]

if __name__ == '__main__':
    roomy = shoot([(drawn(draws, ['-50 -50 300 300'] * len(draws), 240), 240, len(draws)) for _, draws, _, _ in SHEETS])
    jobs = []
    for (name, draws, row, sizes), img in zip(SHEETS, roomy):
        views = boxes(img, len(draws), 240)
        print(name, views)
        jobs += [(name, drawn(draws, views, px), px, row) for px in sizes]
    for (name, svgs, px, row), img in zip(jobs, shoot([j[1:] for j in jobs])):
        for i in range(len(svgs)):
            if not img.getchannel('A').crop((i % row * px, i // row * px, i % row * px + px, i // row * px + px)).getbbox(): sys.exit(f'{name} {i} came out empty')
        at = root / f'assets/{name}/{px}.png'
        os.makedirs(at.parent, exist_ok=True)
        img.save(at, optimize=True)
        print(name, px, img.size, at.stat().st_size, 'bytes')
