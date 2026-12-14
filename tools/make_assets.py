#!/usr/bin/env python3
"""Build the data of the Dreamcast port: font textures and, optionally, tables.

Inputs:
  assets/menu_font.png    menu font (256x64, 16 glyphs per row)
  assets/font_32x26.png   scroller font (256x213, 8 glyphs per row)
  scrollerold.js          only with --js: the HTML5 intro (tables, scroll
                          text). Not in the repository, it comes from
                          https://flashtro.com/echelon-trainer-menu/

Outputs:
  data/menu_font.tex      256x64, 8bpp paletted, twiddled for the PVR
  data/font.tex           256x256, 8bpp paletted, twiddled for the PVR
  src/tables.c, tables.h  only with --js: palette, sine tables, colour table,
                          scroll text

The palette is made from the colours of the two fonts and is stored in
src/tables.c. Without --js that file is not written, so the script stops if
the fonts no longer match its palette.

Usage (needs Pillow):
  python -I tools/make_assets.py                         textures only
  python -I tools/make_assets.py --js scrollerold.js     textures and tables
"""

import argparse
import os
import re
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def js_array(js, name):
    m = re.search(name + r'\s*=\s*\[(.*?)\]', js, re.S)
    if not m:
        sys.exit('array %s not found' % name)
    return [float(v) for v in m.group(1).split(',') if v.strip()]


def js_scroll_text(js):
    m = re.search(r'const stext = "(.*?)";', js)
    if not m:
        sys.exit('scroll text not found')
    return m.group(1).replace("\\'", "'")


def committed_palette():
    """The palette in src/tables.c, as ARGB words."""
    with open(os.path.join(ROOT, 'src', 'tables.c'), encoding='latin-1') as f:
        m = re.search(r'pal_argb\[PAL_SIZE\] = \{(.*?)\}', f.read(), re.S)
    if not m:
        sys.exit('palette not found in src/tables.c')
    return [int(v, 16) for v in re.findall(r'0x[0-9a-fA-F]+', m.group(1))]


def twiddle(x, y):
    """PVR twiddled index inside a square: y bits on even, x bits on odd."""
    t = 0
    bit = 0
    while (x >> bit) or (y >> bit):
        t |= ((y >> bit) & 1) << (2 * bit)
        t |= ((x >> bit) & 1) << (2 * bit + 1)
        bit += 1
    return t


def to_texture(img, tw, th, colour_index):
    """Paletted, twiddled texture; index 0 = transparent."""
    rgba = img.convert('RGBA')
    w, h = rgba.size
    side = min(tw, th)
    out = bytearray(tw * th)
    px = rgba.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            idx = colour_index[(r, g, b)] if a >= 128 else 0
            block = (x // side) + (y // side)
            out[block * side * side + twiddle(x % side, y % side)] = idx
    return bytes(out)


def c_float(v):
    s = '%.7g' % v
    if '.' not in s and 'e' not in s:
        s += '.0'
    return s + 'f'


def c_floats(values, per_line=8):
    lines = []
    for i in range(0, len(values), per_line):
        lines.append('    ' + ', '.join(c_float(v) for v in values[i:i + per_line]) + ',')
    return '\n'.join(lines)


def c_ints(values, per_line=12):
    lines = []
    for i in range(0, len(values), per_line):
        lines.append('    ' + ', '.join('%d' % v for v in values[i:i + per_line]) + ',')
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description='Build data/*.tex and, with --js, src/tables.c.')
    parser.add_argument('--js', metavar='PATH',
                        help='scrollerold.js of the HTML5 version, to rebuild src/tables.c too')
    args = parser.parse_args()

    menu = Image.open(os.path.join(ROOT, 'assets', 'menu_font.png'))
    font = Image.open(os.path.join(ROOT, 'assets', 'font_32x26.png'))

    # One shared palette (bank 0): index 0 transparent, then every opaque colour.
    palette = [None]
    for img in (menu, font):
        rgba = img.convert('RGBA')
        for r, g, b, a in sorted(set(rgba.get_flattened_data() if hasattr(rgba, 'get_flattened_data') else rgba.getdata())):
            if a >= 128 and (r, g, b) not in palette:
                palette.append((r, g, b))
    if len(palette) > 256:
        sys.exit('too many colours')
    colour_index = {c: i for i, c in enumerate(palette) if c}
    pal_words = [0x00000000] + [0xff000000 | (r << 16) | (g << 8) | b for r, g, b in palette[1:]]
    if not args.js and pal_words != committed_palette():
        sys.exit('the colours of the fonts changed: run again with --js to update src/tables.c')

    os.makedirs(os.path.join(ROOT, 'data'), exist_ok=True)
    with open(os.path.join(ROOT, 'data', 'menu_font.tex'), 'wb') as f:
        f.write(to_texture(menu, 256, 64, colour_index))
    with open(os.path.join(ROOT, 'data', 'font.tex'), 'wb') as f:
        f.write(to_texture(font, 256, 256, colour_index))

    print('textures: palette of %d colours' % len(pal_words))
    if args.js:
        write_tables(args.js, pal_words)


def write_tables(js_path, pal_words):
    """src/tables.c and src/tables.h, from the HTML5 intro and the palette."""
    with open(js_path, encoding='latin-1') as f:
        js = f.read()

    sinx = js_array(js, 'var sinx')
    sinz = js_array(js, 'var sinz')
    colours = [int(v) for v in js_array(js, 'const scrollcoltable')]
    text = js_scroll_text(js)
    text_c = text.replace('\\', '\\\\').replace('"', '\\"')

    src = '''/* Generated by tools/make_assets.py from orig/scrollerold.js - do not edit. */

#include "tables.h"

/* PVR palette (ARGB8888), shared by the menu text and the font. */
const unsigned int pal_argb[PAL_SIZE] = {
%s
};

/* sinx / sinz of the original (tunnel rotation and depth). */
const float sinx[SINX_LEN] = {
%s
};

const float sinz[SINZ_LEN] = {
%s
};

/* scrollcoltable: 129 RGB triplets (copper colours). */
const unsigned char coltable[COLTABLE_LEN] = {
%s
};

const char scroll_text[] = "%s";
''' % ('    ' + ', '.join('0x%08x' % w for w in pal_words),
       c_floats(sinx), c_floats(sinz), c_ints(colours), text_c)

    hdr = '''/* Generated by tools/make_assets.py - do not edit. */

#ifndef TABLES_H
#define TABLES_H

#define PAL_SIZE     %d
#define SINX_LEN     %d
#define SINZ_LEN     %d
#define COLTABLE_LEN %d

extern const unsigned int pal_argb[PAL_SIZE];
extern const float sinx[SINX_LEN];
extern const float sinz[SINZ_LEN];
extern const unsigned char coltable[COLTABLE_LEN];
extern const char scroll_text[];

#endif
''' % (len(pal_words), len(sinx), len(sinz), len(colours))

    with open(os.path.join(ROOT, 'src', 'tables.c'), 'w', newline='\n') as f:
        f.write(src)
    with open(os.path.join(ROOT, 'src', 'tables.h'), 'w', newline='\n') as f:
        f.write(hdr)

    print('tables: sinx %d, sinz %d, colours %d, text %d chars'
          % (len(sinx), len(sinz), len(colours), len(text)))


if __name__ == '__main__':
    main()
