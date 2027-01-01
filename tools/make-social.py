#!/usr/bin/env python3
"""The picture shown where a link to the project is pasted (GitHub's social preview), 1280x640:
    python tools/make-social.py
It writes packaging/social.png, out of assets/logo, assets/pieces, docs/img/game.png and the app's own bold font. Needs Pillow."""
import os
from PIL import Image, ImageDraw, ImageFont
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
W, H, K = 1280, 640, 2  # K: drawn this much larger, then made smaller
GROUND, LOW, YELLOW, SOFT = (62, 40, 90), (26, 16, 44), (255, 210, 63), (214, 200, 232)
im = Image.new('RGB', (W * K, H * K))
d = ImageDraw.Draw(im)
for y in range(H * K): d.line([(0, y), (W * K, y)], fill=tuple(round(a + (b - a) * y / (H * K)) for a, b in zip(GROUND, LOW)))
def font(size): return ImageFont.truetype('assets/fonts/bold-kr.otf', size * K)
logo = Image.open('assets/logo/224.png').convert('RGBA').resize((220 * K, 220 * K), Image.LANCZOS)
im.paste(logo, (84 * K, 72 * K), logo)
d.text((80 * K, 318 * K), 'BananaTwelve', font=font(88), fill=YELLOW)
d.text((84 * K, 436 * K), 'Twelve cells. Mind the peels.', font=font(36), fill=SOFT)
sheet = Image.open('assets/pieces/240.png').convert('RGBA')
for i in range(6):
    one = sheet.crop((i % 3 * 240, i // 3 * 240, i % 3 * 240 + 240, i // 3 * 240 + 240)).resize((84 * K, 84 * K), Image.LANCZOS)
    im.paste(one, ((84 + i * 92) * K, 512 * K), one)
game = Image.open('docs/img/game.png').convert('RGB')
h = 592 * K; w = round(game.width * h / game.height); x, y = W * K - w - 60 * K, (H * K - h) // 2
mask = Image.new('L', (w, h), 0); ImageDraw.Draw(mask).rounded_rectangle([0, 0, w - 1, h - 1], 18 * K, fill=255)
im.paste(game.resize((w, h), Image.LANCZOS), (x, y), mask)
im.resize((W, H), Image.LANCZOS).save('packaging/social.png', optimize=True)
