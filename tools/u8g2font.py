"""Lecture des polices u8g2 de M5GFX (efont), pour en extraire quelques caracteres."""
import re

ESCAPES = {'n': 10, 't': 9, 'r': 13, 'a': 7, 'b': 8, 'f': 12, 'v': 11, '\\': 92, '"': 34, "'": 39, '?': 63}


def c_string(source, name):
    start = re.search(r'\b%s\[\d+\][^=]*=' % name, source).end()
    data = bytearray()
    for line in source[start:].split('\n'):
        line = line.strip()
        if not line:
            continue
        for token in re.finditer(r'\\([0-7]{1,3})|\\x([0-9A-Fa-f]{2})|\\(.)|([^\\])', line[line.index('"') + 1:line.rindex('"')]):
            octal, hexa, escape, plain = token.groups()
            data.append(int(octal, 8) if octal else int(hexa, 16) if hexa else ESCAPES[escape] if escape else ord(plain))
        if line.endswith(';'):
            return bytes(data) + b'\0'


class U8g2:
    def __init__(self, data):
        self.data = data
        self.offsets = {}
        self.bits = data[2:9]  # zeros, uns, largeur, hauteur, x, y, avance
        unicode = 23 + (data[21] << 8 | data[22])
        # la table de saut : le premier decalage mene au premier caractere au-dela de 255
        pos = unicode + (data[unicode] << 8 | data[unicode + 1])
        while data[pos] or data[pos + 1]:
            self.offsets[data[pos] << 8 | data[pos + 1]] = pos + 3
            pos += data[pos + 2]

    def glyph(self, char):
        """(pixels depuis le curseur et la ligne de base, avance) ou None"""
        start = self.offsets.get(ord(char))
        if start is None:
            return None
        position = start * 8

        def take(count):
            nonlocal position
            value = 0
            for i in range(count):
                value |= (self.data[position // 8] >> (position % 8) & 1) << i
                position += 1
            return value

        zeros, ones, bw, bh, bx, by, bd = self.bits
        width, height = take(bw), take(bh)
        x = take(bx) - (1 << (bx - 1))
        y = take(by) - (1 << (by - 1))
        advance = take(bd) - (1 << (bd - 1))
        flat = []
        while width and len(flat) < width * height:
            a, b = take(zeros), take(ones)
            while True:
                flat += [0] * a + [1] * b
                if not take(1):
                    break
        top = -(height + y)
        return {(x + i % width, top + i // width) for i, bit in enumerate(flat[:width * height]) if bit}, advance
