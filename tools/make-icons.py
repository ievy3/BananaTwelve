#!/usr/bin/env python3
"""Draws assets/icons/<px>.png: the app's own signs, white on nothing, side by side in the order of src/ui/icons.h (which it
writes too). On Windows, with Pillow and Edge or Chrome:   python tools/make-icons.py
Only needed again when a drawing here changes: the pictures are kept in the project."""
import io, os, pathlib, subprocess, sys, tempfile
from PIL import Image
root = pathlib.Path(__file__).resolve().parent.parent
browser = next((p for p in (r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe', r'C:\Program Files\Google\Chrome\Application\chrome.exe') if os.path.exists(p)), None)
if not browser: sys.exit('needs Edge or Chrome')
def p(d): return f'<path d="{d}"/>'
def dot(x, y, r=1.3): return f'<circle cx="{x}" cy="{y}" r="{r}" fill="#fff" stroke="none"/>'
def ring(x, y, r): return f'<circle cx="{x}" cy="{y}" r="{r}"/>'
def box(x, y, w, h, r=2): return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}"/>'
# (on 24x24, lines 2 wide)
ICONS = {
    'Bolt': p('M13.5 2.5 5 13.5h6l-1.5 8L19 10h-6.3z'),
    'Robot': box(4, 8, 16, 11, 3) + p('M12 8V4.5M1.8 12.5v3M22.2 12.5v3') + dot(12, 3.6, 1.6) + dot(9, 13, 1.5) + dot(15, 13, 1.5) + p('M9.5 16.2h5'),
    'Tv': box(2.5, 6.5, 19, 13, 2.5) + p('m8 2.5 4 4 4-4') + '<path d="m10.3 10 4.6 3-4.6 3z" fill="#fff"/>',
    'People': ring(8.5, 8, 3.5) + p('M2 20c0-3.8 2.8-6.3 6.5-6.3S15 16.200 15 20M16 4.700a3.5 3.5 0 0 1 0 6.600M18 14.300c2.500.900 4 2.900 4 5.700'),
    'Gear': ring(12, 12, 3.2) + ''.join(f'<path d="M12 2.300v3.400" transform="rotate({a} 12 12)"/>' for a in range(0, 360, 45)) + ring(12, 12, 6.6),
    'User': ring(12, 8, 4) + p('M4.500 20.500c0-4 3.200-6.800 7.500-6.800s7.500 2.800 7.500 6.800'),
    'Globe': ring(12, 12, 9.2) + p('M2.800 12h18.400M12 2.800c2.600 2.600 3.900 5.700 3.900 9.200s-1.300 6.600-3.900 9.200c-2.600-2.600-3.900-5.700-3.900-9.200S9.400 5.400 12 2.800'),
    'Moon': p('M20.500 14.200A8.700 8.700 0 0 1 9.800 3.500a8.700 8.700 0 1 0 10.700 10.700z'),
    'Sun': ring(12, 12, 4) + ''.join(f'<path d="M12 1.800v2.400" transform="rotate({a} 12 12)"/>' for a in range(0, 360, 45)),
    'Touch': p('M9 11.500V5a1.800 1.800 0 0 1 3.600 0v5.500l5 1.100c1.300.300 2.100 1.400 1.900 2.700l-.700 4.200c-.300 1.700-1.500 2.900-3.200 2.900h-3.300c-1.200 0-2.200-.500-2.900-1.500L5 14.800c-1-1.500 1-3.100 2.300-1.900z'),
    'Ask': ring(12, 12, 9.2) + p('M9.300 9.300a2.800 2.800 0 1 1 4.100 2.500c-.900.500-1.400 1-1.400 2') + dot(12, 17),
    'Sound': p('M11 4.500 6.300 8.500H3v7h3.300l4.700 4zM15 9a4.200 4.200 0 0 1 0 6M17.800 5.800a8.700 8.700 0 0 1 0 12.400'),
    'Mute': p('M11 4.500 6.300 8.500H3v7h3.300l4.700 4zM15.500 9.500l5.500 5.500M21 9.500 15.500 15'),
    'Update': p('M12 3v11.500M7.200 10.200 12 15l4.800-4.800M4 20.500h16'),
    'Left': p('m15 4.500-7.500 7.500 7.500 7.500'),
    'Right': p('m9 4.500 7.500 7.500-7.500 7.500'),
    'Flip': p('M7 20V4.500M3 8.500l4-4 4 4M17 4v15.500M13 15.500l4 4 4-4'),
    'Menu': p('M4 6.500h16M4 12h16M4 17.500h16'),
    'Flag': p('M5.500 21.500V3.500M5.500 4.500c4-2.500 8.500 2.500 13.500 0v9c-5 2.500-9.500-2.500-13.500 0'),
    'Home': p('M3.500 11 12 3.500l8.500 7.500M5.800 9.500v11h12.400v-11M10 20.500v-6h4v6'),
    'Plus': p('M12 4.500v15M4.500 12h15'),
    'Draw': p('M5 9h14M5 15h14'),
    'Undo': p('M8.500 4.500 4 9l4.500 4.500M4.500 9H14a5.500 5.500 0 0 1 0 11H8'),
    'Clock': ring(12, 12, 9.2) + p('M12 6.500V12l3.800 2.500'),
    'NoClock': p('M12 12c-2-2.800-3.700-4-5.500-4a4 4 0 0 0 0 8c1.800 0 3.500-1.200 5.500-4s3.700-4 5.500-4a4 4 0 0 1 0 8c-1.800 0-3.500-1.200-5.500-4z'),
    'Trophy': p('M7.500 3.500h9v6a4.500 4.500 0 0 1-9 0zM7.500 5.500H3.500c0 3.300 1.500 5 4.300 5.200M16.500 5.500h4c0 3.300-1.500 5-4.300 5.200M12 14v3.500M8 20.500h8M9.500 20.500c0-1.800 1-3 2.500-3s2.500 1.200 2.500 3'),
    'Phone': box(6.500, 2, 11, 20, 2.500) + p('M10.800 18.700h2.400'),
    'Search': ring(10.500, 10.500, 7) + p('m15.700 15.700 5.300 5.300'),
    'Check': p('m4.500 12.500 5 5 10-11'),
    'Close': p('m5.500 5.500 13 13M18.500 5.500l-13 13'),
    'Info': ring(12, 12, 9.2) + p('M12 11v6') + dot(12, 7.300),
    'Wifi': p('M2.500 9.300a14 14 0 0 1 19 0M6 13a9 9 0 0 1 12 0M9.300 16.600a4.200 4.200 0 0 1 5.400 0') + dot(12, 20, 1.500),
    'NoWifi': p('M3 3l18 18M2.500 9.300c1.300-1.200 2.800-2.100 4.400-2.700M11.500 5.600c3.700-.100 7.200 1.100 10 3.700M6 13a9 9 0 0 1 4.300-2.200M9.300 16.600a4.200 4.200 0 0 1 5.400 0') + dot(12, 20, 1.500),
    'Exit': p('M13.500 3.500h-8v17h8M10 12h11M17 8l4 4-4 4'),
    'Key': ring(7.500, 15.500, 4.500) + p('M10.800 12.200 20 3M15.500 7.500l3 3'),
    'Eye': p('M2 12c2.500-4.700 5.800-7 10-7s7.500 2.300 10 7c-2.500 4.700-5.800 7-10 7S4.500 16.700 2 12z') + ring(12, 12, 3),
    'Again': p('M20.500 12a8.500 8.500 0 1 1-2.700-6.200L20.500 8.500M20.500 3.500v5h-5'),
    'Star': p('m12 2.800 2.800 6 6.500.800-4.800 4.500 1.300 6.500-5.800-3.300-5.800 3.300 1.300-6.500L2.700 9.600l6.500-.800z'),
    'Cup': p('M4.500 8.500h12.500v6.500a5 5 0 0 1-5 5H9.500a5 5 0 0 1-5-5zM17 10.500h1.500a2.700 2.700 0 0 1 0 5.400H17M8 2.500v2.500M13 2.500v2.500'),
    'Play': '<path d="M7 4.200v15.600L19.500 12z" fill="#fff"/>',
    'Puzzle': p('M9 6V5.200a2.400 2.400 0 0 1 4.800 0V6H18v4.300h.800a2.400 2.400 0 0 1 0 4.800H18V20H4.500v-4.900h1.100a2.400 2.400 0 0 0 0-4.800H4.500V6z'),
    'Board': box(3, 3, 18, 18, 2) + '<path d="M3.500 3.500H12V12H3.500zM12 12h8.500v8.500H12z" fill="#fff" stroke="none"/>',
}
svgs = lambda px: ''.join(f'<svg viewBox="0 0 24 24" width="{px}" height="{px}">{d}</svg>' for d in ICONS.values())
os.makedirs(root / 'assets/icons', exist_ok=True)
n = len(ICONS)
for px in (26, 44, 96, 42, 70, 154):    # (26, 44 and 96 units on the RG DS, and the same on the RG DS Plus)
    # (a window has its limits: drawn in rows of 10, laid side by side afterwards)
    rows = (n + 9) // 10
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
        page, shot = pathlib.Path(d) / 'p.html', pathlib.Path(d) / 'p.png'
        page.write_text(f'<!DOCTYPE html><style>*{{margin:0}}body{{display:flex;flex-wrap:wrap;width:{px * 10}px}}svg{{flex:none;display:block;fill:none;stroke:#fff;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}}</style>{svgs(px)}', encoding='utf8')
        subprocess.run([browser, '--headless=new', '--disable-gpu', '--no-first-run', f'--user-data-dir={d}/profile', '--hide-scrollbars', '--force-device-scale-factor=1',
            '--default-background-color=00000000', f'--window-size={max(600, px * 10)},{px * rows + 200}', f'--screenshot={shot}', page.as_uri()], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
        img = Image.open(io.BytesIO(shot.read_bytes())).convert('RGBA')
    out = Image.new('RGBA', (px * 10, px * rows))
    out.paste(img.crop((0, 0, px * 10, px * rows)))
    a = out.getchannel('A')
    for i in range(n):
        if not a.crop((i % 10 * px, i // 10 * px, i % 10 * px + px, i // 10 * px + px)).getbbox(): sys.exit(f'icon {i} came out empty')
    # white all over: only how much of it there is counts (or the edges would be grey)
    out = Image.merge('RGBA', [Image.new('L', out.size, 255)] * 3 + [a])
    out.save(root / f'assets/icons/{px}.png', optimize=True)
    print(px, out.size, (root / f'assets/icons/{px}.png').stat().st_size, 'bytes')
(root / 'src/ui/icons.h').write_text('#pragma once\n// written by tools/make-icons.py: the pictures in assets/icons, ten to a row\nnamespace app\n{\n\tenum class Icon { None = -1, '
    + ', '.join(ICONS) + ', COUNT };\n}\n', encoding='utf8', newline='\n')
