#!/usr/bin/env python
"""Fabrique firmware/src/fonts_latin.h et .cpp : les polices de M5GFX completees avec les lettres accentuees
du francais, de l'espagnol et de l'allemand, composees a partir des lettres d'origine.

  python tools/make_fonts.py [apercu.png]

La hauteur des polices ne change pas (les majuscules accentuees sont un peu tassees), donc la mise en
page des ecrans reste la meme. A lancer apres une compilation (M5GFX doit etre telecharge).
"""
import re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import u8g2font

ROOT = Path(__file__).resolve().parents[1]
FONTS = ROOT / 'firmware/.pio/libdeps/cardputer/M5GFX/src/lgfx/Fonts'
FIRST, LAST = 0x20, 0xFF
ACCENTED = {
    'acute': 'ÁÉÍÓÚáéíóú', 'grave': 'ÀÈÙàèù', 'hat': 'ÂÊÎÔÛâêîôû',
    'dots': 'ÄËÏÖÜäëïöü', 'tilde': 'Ññ',
}
BASE = dict(zip('ÁÉÍÓÚáéíóúÀÈÙàèùÂÊÎÔÛâêîôûÄËÏÖÜäëïöüÑñÇç',
                'AEIOUaeiouAEUaeuAEIOUaeiouAEIOUaeiouNnCc'))


def numbers(text):
    text = re.sub(r'//[^\n]*|/\*.*?\*/', '', text, flags=re.S)
    return [int(n, 0) for n in re.findall(r'-?(?:0x[0-9A-Fa-f]+|\d+)', text)]


class Glyph:
    """pixels : ensemble de (x, y), x depuis le curseur, y depuis la ligne de base (negatif au-dessus)"""
    def __init__(self, pixels, advance):
        self.pixels, self.advance = set(pixels), advance

    def box(self):
        xs, ys = [x for x, _ in self.pixels], [y for _, y in self.pixels]
        return min(xs), min(ys), max(xs), max(ys)


def read_gfx(name):
    source = (FONTS / 'GFXFF' / (name + '.h')).read_text(errors='replace')
    bitmap = numbers(source.split('Bitmaps[] PROGMEM = {')[1].split('};')[0])
    table = source.split('Glyphs[] PROGMEM = {')[1].split('};')[0]
    table = re.sub(r'//[^\n]*', '', table)
    glyphs = {}
    for code, group in enumerate(re.findall(r'\{([^{}]+)\}', table), 0x20):
        offset, w, h, advance, xo, yo = numbers(group)
        bits = ''.join(f'{b:08b}' for b in bitmap[offset:offset + (w * h + 7) // 8])
        glyphs[chr(code)] = Glyph({(x + xo, y + yo) for y in range(h) for x in range(w)
                                   if bits[y * w + x] == '1'}, advance)
    advance_y = numbers(source.split('const GFXfont')[1].split('0x7E,')[1].split('}')[0])[0]
    return glyphs, advance_y


def read_font2():
    source = (FONTS / 'Font16.h').read_text(errors='replace')
    widths = numbers(source.split('widtbl_f16[96] =')[1].split('{', 1)[1].split('#ifdef')[0])
    rest = source.split('#else')[1].split('#endif')[0] + source.split('#endif')[1].split('};')[0]
    widths += numbers(rest)
    assert len(widths) >= 96, len(widths)
    glyphs = {}
    for code in range(0x20, 0x80):
        found = re.search(r'chr_f16_%02X\[(\d+)\][^{]*\{(.*?)\};' % code, source, re.S)
        data = numbers(found.group(2))
        w = widths[code - 0x20]
        stride = (w + 6) >> 3
        pixels = {(x, y - 12) for y in range(16) for x in range(stride * 8)
                  if x < w and data[y * stride + x // 8] & (0x80 >> (x % 8))}
        glyphs[chr(code)] = Glyph(pixels, w)
    return glyphs, 16


def stroke(glyphs):
    """epaisseur d'un trait : la largeur du 'l'"""
    x0, _, x1, _ = glyphs['l'].box()
    return x1 - x0 + 1


def squash(glyph, rows):
    """retire "rows" lignes au milieu d'une majuscule (les lignes doublees d'abord), le bas ne bouge pas"""
    x0, top, x1, bottom = glyph.box()
    lines = [{x for x, y in glyph.pixels if y == row} for row in range(top, bottom + 1)]
    middle = (len(lines) - 1) / 2
    for _ in range(rows):
        same = [i for i in range(2, len(lines) - 2) if lines[i] == lines[i - 1]]
        pick = min(same or range(2, len(lines) - 2), key=lambda i: abs(i - middle))
        del lines[pick]
    start = bottom - len(lines) + 1
    return Glyph({(x, start + i) for i, line in enumerate(lines) for x in line}, glyph.advance)


def mark(kind, height, thick, width):
    """pixels d'un accent, coin haut gauche en (0, 0), et sa largeur"""
    pen = max(1, min(thick, height - 1))
    if kind == 'dots':
        side = max(1, min(thick + (thick > 1), height))
        gap = max(side, min(width - 2 * side, side + 1 + side // 2))
        xs = [0, side + gap]
        return {(x + i, height - side + j) for x in xs for i in range(side) for j in range(side)}, 2 * side + gap
    if kind in ('acute', 'grave'):
        run = max(1, height)
        pixels = set()
        for j in range(height):
            x = (height - 1 - j) * run // height if kind == 'acute' else j * run // height
            pixels |= {(x + i, j) for i in range(max(1, pen))}
        return pixels, max(x for x, _ in pixels) + 1
    if kind == 'hat':
        pixels = set()
        for j in range(height):
            for x in (height - 1 - j, height - 1 + j):
                pixels |= {(x + i, j) for i in range(pen)}
        return pixels, max(x for x, _ in pixels) + 1
    # tilde
    span = max(4, min(width, height * 3))
    pixels = set()
    for x in range(span):
        phase = x / (span - 1)
        low = 0.25 <= phase < 0.5 or phase >= 0.95
        high = height - 1 if x == 0 or 0.55 < phase < 0.8 else 0
        y = min(height - 1, 1 if x == 0 else (0 if phase < 0.45 else (height - 1 if phase < 0.95 else 0)))
        for k in range(max(1, pen)):
            pixels.add((x, min(height - 1, y + k)))
    return pixels, span


def compose(glyphs, letter, kind, ascent, height, thick):
    base = glyphs[letter]
    if letter == 'i':  # sans son point
        xtop = glyphs['x'].box()[1]
        base = Glyph({(x, y) for x, y in base.pixels if y >= xtop}, base.advance)
    x0, top, x1, _ = base.box()
    gap = 1 if height <= 4 else 2
    missing = height + gap - (ascent + top)  # place au-dessus de la lettre
    if missing > 0:
        base = squash(base, missing)
        x0, top, x1, _ = base.box()
    pixels, width = mark(kind, height, thick, x1 - x0 + 1)
    left = x0 + (x1 - x0 + 1 - width) // 2
    above = top - gap - height
    return Glyph(base.pixels | {(left + x, above + y) for x, y in pixels}, base.advance)


def flip(glyph, top):
    """? et ! retournes, haut de la lettre en "top" """
    x0, y0, x1, y1 = glyph.box()
    return Glyph({(x0 + x1 - x, top + y1 - y) for x, y in glyph.pixels}, glyph.advance)


def complete(glyphs, height, thick):
    ascent = max(-g.box()[1] for g in glyphs.values() if g.pixels)
    for kind, letters in ACCENTED.items():
        for letter in letters:
            glyphs[letter] = compose(glyphs, BASE[letter], kind, ascent, height, thick)
    # cedille sous la ligne de base
    for letter in 'Çç':
        base = glyphs[BASE[letter]]
        x0, _, x1, bottom = base.box()
        mid = (x0 + x1) // 2
        size = max(1, thick)
        tail = {(mid + i, bottom + 1 + j) for i in range(size) for j in range(max(1, height // 2))}
        low = bottom + max(1, height // 2) + 1
        tail |= {(mid - i, low + j) for i in range(height // 2 + 1) for j in range(max(1, thick - 1))}
        glyphs[letter] = Glyph(base.pixels | tail, base.advance)
    xtop = glyphs['x'].box()[1]
    glyphs['¿'] = flip(glyphs['?'], xtop)
    glyphs['¡'] = flip(glyphs['!'], xtop)
    # eszett : un B dont le fut descend, ouvert en bas a gauche
    b = glyphs['B']
    x0, top, x1, bottom = b.box()
    pixels = {(x, y) for x, y in b.pixels
              if not (y > bottom - thick - (bottom - top) // 14 and x0 + thick - 1 < x < x0 + thick + max(1, (x1 - x0) // 4))
              and not (y < top + max(1, (bottom - top) // 10) and x < x0 + max(1, thick // 2 + 1))}
    pixels |= {(x0 + i, bottom + 1 + j) for i in range(thick) for j in range(max(1, (bottom - top) // 6))}
    glyphs['ß'] = Glyph(pixels, b.advance)
    # degre : un petit rond en haut
    r = max(1, height // 2 + 1)
    cap = glyphs['H'].box()[1]
    ring = {(1 + x, cap + y) for x in range(2 * r + 1) for y in range(2 * r + 1)
            if (r - max(1, thick - 1) - 0.4) ** 2 < (x - r) ** 2 + (y - r) ** 2 <= (r + 0.4) ** 2}
    glyphs['°'] = Glyph(ring, 2 * r + 3)
    return glyphs


# Japonais : glyphes repris des polices efont de M5GFX. Les grosses polices ne recoivent que les kana
# et les kanji des textes qu'elles affichent (cles anglaises ci-dessous).
KANA = [chr(c) for c in range(0x3041, 0x3094)] + [chr(c) for c in range(0x30A1, 0x30F5)] + ["ー"]
# Toute cle ecrite dans un de ces fichiers peut etre affichee avec la police : ses kanji sont ajoutes.
BIG_SOURCES = {
    'bold9': 'main clock transfer daysleft',
    'bold12': 'airmouse arcadegames cartravel daysleft dice game gamepad keyboard level motiongames player relax remote soundbox soundgames weather',
    'bold18': '',
    'bold24': 'soundgames toys',
}


def big_texts(name, table):
    source = ''.join((ROOT / 'firmware/src' / (f + '.cpp')).read_text(encoding='utf-8') for f in BIG_SOURCES[name].split())
    return [ja for key, ja in table.items() if '"%s"' % key in source] + (KANA if source else [])


def japanese():
    """(cle anglaise -> texte japonais), caracteres des tables de i18n.cpp"""
    table = {}
    for path in (ROOT / 'firmware/i18n').glob('*.txt'):
        for line in path.read_text(encoding='utf-8').splitlines():
            fields = line.split('|')
            if len(fields) == 5 and not line.startswith('#'):
                table[fields[0]] = fields[4]
    return table, (ROOT / 'firmware/src/i18n.cpp').read_text(encoding='utf-8')


def add_japanese(glyphs, efont, texts):
    """ajoute les caracteres au-dela de Latin-1 presents dans "texts" ; la hauteur de la police ne change pas"""
    top = min(g.box()[1] for g in glyphs.values() if g.pixels)
    bottom = max(g.box()[3] for g in glyphs.values() if g.pixels)
    source = (FONTS / 'efont/lgfx_efont_ja.c').read_text(errors='replace')
    font = u8g2font.U8g2(u8g2font.c_string(source, 'lgfx_efont_ja_' + efont))
    for char in sorted(set(''.join(texts))):
        if ord(char) <= LAST:
            continue
        found = font.glyph(char)
        assert found, f'{char} (U+{ord(char):04X}) absent de efont {efont}'
        glyphs[char] = Glyph(*found)
        if glyphs[char].pixels:
            _, y0, _, y1 = glyphs[char].box()
            assert y0 >= top and y1 <= bottom, f'{char} depasse la hauteur de la police ({y0} {y1} / {top} {bottom})'


def emit(name, glyphs, advance_y, box=None):
    bitmap, table = [], []
    codes = list(range(FIRST, LAST + 1)) + sorted(ord(c) for c in glyphs if ord(c) > LAST)
    ranges = []  # [premier, dernier, rang du premier dans la table]
    for index, code in enumerate(codes):
        if ranges and code == ranges[-1][1] + 1:
            ranges[-1][1] = code
        else:
            ranges.append([code, code, index])
    for code in codes:
        glyph = glyphs.get(chr(code))
        if not glyph:
            table.append((len(bitmap), 0, 0, 0 if code > 0x7E else glyphs[' '].advance, 0, 0))
            continue
        if code == 0x20 and box:  # l'espace donne sa hauteur a la police
            table.append((len(bitmap), 1, box[1] - box[0], glyph.advance, 0, box[0]))
            bitmap += [0] * ((box[1] - box[0] + 7) // 8)
            continue
        if not glyph.pixels:
            table.append((len(bitmap), 0, 0, glyph.advance, 0, 0))
            continue
        x0, y0, x1, y1 = glyph.box()
        bits = ''.join('1' if (x, y) in glyph.pixels else '0'
                       for y in range(y0, y1 + 1) for x in range(x0, x1 + 1))
        bits += '0' * (-len(bits) % 8)
        table.append((len(bitmap), x1 - x0 + 1, y1 - y0 + 1, glyph.advance, x0, y0))
        bitmap += [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]
    out = [f'static const uint8_t {name}Bitmap[] PROGMEM = {{']
    out += ['    ' + ','.join(map(str, bitmap[i:i + 24])) + ',' for i in range(0, len(bitmap), 24)]
    out += ['};', f'static const lgfx::GFXglyph {name}Glyphs[] PROGMEM = {{']
    out += ['    ' + ''.join('{%d,%d,%d,%d,%d,%d},' % g for g in table[i:i + 6]) for i in range(0, len(table), 6)]
    out += ['};', f'static const lgfx::EncodeRange {name}Ranges[] = {{']
    out += ['    ' + ''.join('{0x%X,0x%X,%d},' % tuple(r) for r in ranges[i:i + 6]) for i in range(0, len(ranges), 6)]
    out += ['};', f'const lgfx::GFXfont {name}((uint8_t*){name}Bitmap, (lgfx::GFXglyph*){name}Glyphs, '
            f'0x{FIRST:02X}, 0x{codes[-1]:X}, {advance_y}, {len(ranges)}, (lgfx::EncodeRange*){name}Ranges);', '']
    return out, len(bitmap) + 8 * len(table) + 6 * len(ranges)


def preview(fonts, path):
    from PIL import Image
    lines = ['ÀÂÄÇÈÉÊËÎÏÔÖÙÛÜÁÍÓÚÑ ß¿¡°', 'àâäçèéêëîïôöùûüáíóúñ Hxl',
             'Réglages Über Ñandú Größe', '¿Qué hora es? ¡Éxito!']
    sheet = Image.new('L', (720, 700), 0)
    y = 10
    for glyphs, advance_y, _ in fonts:
        for line in lines:
            x, base = 6, y + advance_y * 3 // 4
            for c in line:
                g = glyphs.get(c)
                if not g:
                    continue
                for px, py in g.pixels:
                    if 0 <= x + px < 720 and 0 <= base + py < 700:
                        sheet.putpixel((x + px, base + py), 255)
                x += g.advance
            y += advance_y
        y += 6
    sheet.crop((0, 0, 720, min(y, 700))).resize((1440, min(y, 700) * 2), 0).save(path)


def main():
    out = ['// Fabrique par tools/make_fonts.py : ne pas modifier a la main.',
           '// Polices de M5GFX (Font2 et FreeSans, licences d\'origine) completees avec les lettres accentuees ;'
           , '// japonais : extrait des polices efont, (c) 2000-2001 /efont/ The Electronic Font Open Laboratory (voir COPYRIGHT-efont.txt).',
           '#include "fonts_latin.h"', '', 'namespace Fonts {', '']
    total, fonts = 0, []
    table, tables = japanese()
    efont = {'bold9': '14_b', 'bold12': '16_b', 'bold18': '24_b', 'bold24': '24_b'}
    glyphs, advance = read_font2()
    complete(glyphs, 2, 1)
    add_japanese(glyphs, '14', list(table.values()) + [tables] + KANA + ['、。！？（）「」・'])
    lines, size = emit('small', glyphs, advance, box=(-12, 4))
    out += lines
    total += size
    fonts.append((glyphs, advance, 'small'))
    for name, source, height in (('bold9', 'FreeSansBold9pt7b', 3), ('bold12', 'FreeSansBold12pt7b', 4),
                                 ('bold18', 'FreeSansBold18pt7b', 5), ('bold24', 'FreeSansBold24pt7b', 7)):
        glyphs, advance = read_gfx(source)
        complete(glyphs, height, stroke(glyphs))
        add_japanese(glyphs, efont[name], big_texts(name, table))
        lines, size = emit(name, glyphs, advance)
        out += lines
        total += size
        fonts.append((glyphs, advance, name))
    out += ['}  // namespace Fonts', '']
    (ROOT / 'firmware/src/fonts_latin.cpp').write_text('\n'.join(out), encoding='utf-8')
    header = out[:3] + ['#pragma once', '', '#include <M5GFX.h>', '', 'namespace Fonts {',
                        '// "small" remplace Font2, les autres FreeSansBold 9, 12, 18 et 24 points']
    header += [f'extern const lgfx::GFXfont {name};' for _, _, name in fonts] + ['}  // namespace Fonts', '']
    (ROOT / 'firmware/src/fonts_latin.h').write_text('\n'.join(header), encoding='utf-8')
    print(f'fonts_latin : {total} octets en flash')
    if len(sys.argv) > 1:
        preview(fonts[:3], sys.argv[1])


if __name__ == '__main__':
    main()
