#!/usr/bin/env python3
"""
mklogos.py - the game menu's logos of the Konami games, from their title screens.

    hosttest/build.sh
    tools/mklogos.py ~/roms/arcade [--sheet logos.png] [GAME ...]

The ROM sets are not part of this project. Each game's title screen is taken from
your own set by the host harness, the title is cut out, scaled to fit 224x96 and
written as galagino/data/<game>_logo.h, run-length coded as gal_menu.c reads it.
Super Basketball shows no title: its logo is plain text (by Jose, SolverTwins) and
is not made here.

Requires Pillow.
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 224, 96

# folder: (file, frame, the title's box in the 320x240 picture, boxes to blank,
#          a pixel of the ground to take away or None)
TITLES = {
    'GREENBERET': ('gberet', 420, (30, 46, 290, 106), [], None),
    'HYPERSPORTS': ('hyperspt', 1950, (32, 8, 288, 92), [], (40, 12)),
    'JAILBREAK': ('jailbrek', 300, (40, 8, 290, 127), [], None),
    'PINGPONG': ('pingpong', 4920, (95, 40, 225, 78), [], None),
    'MIKIE': ('mikie', 780, (50, 14, 280, 86), [], None),
    'MRGOEMON': ('mrgoemon', 420, (72, 34, 245, 114), [(96, 34, 245, 40)], None),
    'ROADFIGHTER': ('roadf', 540, (74, 26, 250, 117), [], None),
    'SHAOLINSROAD': ('shaolins', 720, (48, 26, 270, 70), [], None),
    'TIMEPILOT84': ('tp84', 440, (55, 20, 265, 100), [], None),
    'TRACKANDFIELD': ('trackfld', 300, (75, 18, 250, 108), [], None),
    'YIEARKUNGFU': ('yiear', 240, (80, 64, 250, 110), [], None),
}


def title(roms, folder):
    name, frame, box, blanks, ground = TITLES[folder]
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([os.path.join(ROOT, 'hosttest/gal_host'), roms, folder, str(frame + 1), str(frame), tmp],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        im = Image.open(os.path.join(tmp, 'frame_%05d.ppm' % frame)).convert('RGB')
    for b in blanks:
        im.paste((0, 0, 0), b)
    if ground:
        px, sky = im.load(), im.getpixel(ground)
        for y in range(im.height):
            for x in range(im.width):
                if px[x, y] == sky:
                    px[x, y] = (0, 0, 0)
    im = im.crop(box)
    im = im.crop(im.getbbox())
    k = min((W - 8) / im.width, (H - 8) / im.height)
    if 0.95 < k < 1.12:
        k = 1  # as the game shows it
    if k != 1:
        big = im.resize((im.width * 6, im.height * 6), Image.NEAREST)
        im = big.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    logo = Image.new('RGB', (W, H))
    logo.paste(im, ((W - im.width) // 2, (H - im.height) // 2))
    return name, logo.quantize(48, dither=Image.Dither.NONE).convert('RGB')


def write(name, logo):
    data = logo.tobytes()
    px = []
    for i in range(0, len(data), 3):
        p = (data[i] >> 3) << 11 | (data[i + 1] >> 2) << 5 | data[i + 2] >> 3
        px.append((p & 0xff) << 8 | p >> 8)
    used = set(px)
    marker = next(m for m in range(1, 65536) if m not in used)
    out, i = [marker], 0
    while i < len(px):
        j = i
        while j < len(px) and px[j] == px[i]:
            j += 1
        out += [marker, j - i - 1, px[i]] if j - i > 3 else px[i:j]
        i = j
    with open(os.path.join(ROOT, 'galagino/data/%s_logo.h' % name), 'w') as f:
        f.write('/* made by tools/mklogos.py */\nconst unsigned short %s_logo[] = {\n' % name)
        f.write(',\n'.join(', '.join('%d' % v for v in out[k:k + 16]) for k in range(0, len(out), 16)))
        f.write('\n};\n')
    return len(out)


def main():
    args = sys.argv[1:]
    sheet = None
    if '--sheet' in args:
        i = args.index('--sheet')
        sheet = args[i + 1]
        del args[i:i + 2]
    if not args:
        raise SystemExit(__doc__)
    logos = []
    for folder in args[1:] or TITLES:
        name, logo = title(os.path.expanduser(args[0]), folder)
        print('%-10s %6d words' % (name, write(name, logo)))
        logos.append(logo)
    if sheet:
        im = Image.new('RGB', (4 * (W + 6), (len(logos) + 3) // 4 * (H + 6)), (70, 70, 70))
        for i, logo in enumerate(logos):
            im.paste(logo, (i % 4 * (W + 6), i // 4 * (H + 6)))
        im.save(sheet)


if __name__ == '__main__':
    main()
