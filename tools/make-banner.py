#!/usr/bin/env python3
"""The READMEs' banners, 1280x320 shown, twice that in the file:
    python tools/make-banner.py
It writes packaging/banner/banner.png and banner-ko.png, out of assets/logo, assets/pieces and the app's own bold font.
The twelve cells lie on their side: yellow plays from the left. Needs Pillow."""
import os
from PIL import Image, ImageDraw, ImageFont
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
os.makedirs('packaging/banner', exist_ok=True)
W, H, K = 1280, 320, 4  # K: drawn this much larger, then halved
GROUND, LOW, YELLOW, SOFT = (62, 40, 90), (26, 16, 44), (255, 210, 63), (214, 200, 232)
WOOD, CELLS, CAMPS = (107, 70, 42), ((226, 199, 154), (213, 183, 135)), ((240, 207, 111), (184, 166, 216))
SIDES = (((255, 240, 194), (185, 124, 28)), ((221, 210, 245), (91, 58, 142)))  # face and edge: yellow, violet
CHIEF, PINEAPPLE, COCONUT, GREEN, HONEY, PEEL = range(6)
sheet = Image.open('assets/pieces/240.png').convert('RGBA')

def picture(i, size): return sheet.crop((i % 3 * 240, i // 3 * 240, i % 3 * 240 + 240, i // 3 * 240 + 240)).resize((size * K, size * K), Image.LANCZOS)

def banner(out, name, size, line):
    im = Image.new('RGBA', (W * K, H * K))
    d = ImageDraw.Draw(im)
    for y in range(H * K): d.line([(0, y), (W * K, y)], fill=tuple(round(a + (b - a) * y / (H * K)) for a, b in zip(GROUND, LOW)) + (255,))
    box = lambda x, y, w, h, r, fill: d.rounded_rectangle([x * K, y * K, (x + w) * K - 1, (y + h) * K - 1], r * K, fill=fill)
    def put(i, x, y, size):
        p = picture(i, size); im.alpha_composite(p, (round(x * K), round(y * K)))
    # the board
    C, G = 88, 4
    bx, by = W - 4 * C - 3 * G - 44, (H - 3 * C - 2 * G) // 2
    at = lambda c, r: (bx + c * (C + G), by + r * (C + G))
    box(bx - 10, by - 10, 4 * C + 3 * G + 20, 3 * C + 2 * G + 20, 16, WOOD)
    for c in range(4):
        for r in range(3): box(*at(c, r), C, C, 8, CAMPS[0] if c == 0 else CAMPS[1] if c == 3 else CELLS[(c + r) % 2])
    def piece(kind, side, c, r):
        x, y = at(c, r); face, edge = SIDES[side]
        box(x + 7, y + 10, C - 14, C - 14, 14, (60, 36, 24)); box(x + 7, y + 7, C - 14, C - 14, 14, edge); box(x + 10, y + 10, C - 20, C - 20, 11, face)
        put(kind, x + 14, y + 14, C - 28)
    for p in ((COCONUT, 0, 0, 0), (CHIEF, 0, 0, 1), (CHIEF, 1, 3, 1), (COCONUT, 1, 3, 2), (GREEN, 1, 2, 0), (PINEAPPLE, 0, 2, 2)): piece(*p)
    # the pineapple has slid over a peel
    y = at(0, 2)[1] + C / 2
    for i in range(12):
        x = at(0, 2)[0] + C / 2 + i * 11.5
        d.ellipse([(x - 3) * K, (y - 3) * K, (x + 3) * K, (y + 3) * K], fill=(185, 124, 28))
    put(PEEL, at(1, 2)[0] + 12, at(1, 2)[1] + 12, C - 24)
    # the name
    logo = Image.open('assets/logo/224.png').convert('RGBA').resize((200 * K, 200 * K), Image.LANCZOS)
    im.alpha_composite(logo, (44 * K, 60 * K))
    font = lambda s: ImageFont.truetype('assets/fonts/bold-kr.otf', s * K)
    d.text((274 * K, 176 * K), name, font=font(size), fill=YELLOW, anchor='ls')
    d.text((277 * K, 226 * K), line, font=font(28), fill=SOFT, anchor='ls')
    print(out, 'text ends at', round(274 + d.textlength(name, font=font(size)) / K), 'board begins at', bx - 10)
    corners = Image.new('L', im.size, 0); ImageDraw.Draw(corners).rounded_rectangle([0, 0, W * K - 1, H * K - 1], 24 * K, fill=255)
    im.putalpha(corners)
    im.resize((W * 2, H * 2), Image.LANCZOS).save(out, optimize=True)

banner('packaging/banner/banner.png', 'BananaTwelve', 74, 'Twelve cells. Mind the peels.')
banner('packaging/banner/banner-ko.png', '바나나 열두칸', 84, '열두 칸, 말 네 개, 미끄러운 껍질.')
