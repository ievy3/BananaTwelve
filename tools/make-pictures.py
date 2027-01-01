#!/usr/bin/env python3
"""The pictures of README and the Store, out of what tests/shots.sh has taken with the scripts pictures, review and light:
    python tools/make-pictures.py <its folder, in English> <its folder, in Korean>
Needs Pillow. docs/img/*.png: both panels, 16 apart; packaging/store/screen-*.png: one panel each."""
import os, sys
from PIL import Image
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
en, ko = sys.argv[1:]
FROM = {'04-review': 'review', '06-light': 'light'}
def panel(folder, shot, side): return Image.open(f'{folder}/{FROM.get(shot, "pictures")}/640x480/{shot}-{side}.bmp').convert('RGB')
def small(im): return im.resize((320, 240), Image.LANCZOS)	# (as most of the Store's)
def both(folder, shot, name):
    a, b = panel(folder, shot, 'top'), panel(folder, shot, 'bottom')
    im = Image.new('RGB', (a.width, a.height * 2 + 16), (14, 9, 24))
    im.paste(a, (0, 0)); im.paste(b, (0, a.height + 16))
    im.save(f'docs/img/{name}.png', optimize=True)
os.makedirs('docs/img', exist_ok=True)
for shot, name in (('01-game', 'game'), ('02-home', 'home'), ('03-puzzle', 'puzzle'), ('04-review', 'review'), ('05-setup', 'setup'), ('06-light', 'light')): both(en, shot, name)
for shot, name in (('01-game', 'game-ko'), ('02-home', 'home-ko')): both(ko, shot, name)
small(panel(en, '01-game', 'top')).save('packaging/store/screen-top.png', optimize=True)
small(panel(en, '01-game', 'bottom')).save('packaging/store/screen-bottom.png', optimize=True)
small(panel(en, '02-home', 'bottom')).save('packaging/store/screen-home.png', optimize=True)
