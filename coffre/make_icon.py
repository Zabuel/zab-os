# Dessine l'icone de Zab-OS Coffre (coffre.ico) : celle de l'Installer, avec un cadenas. Sous 32 points, une version epuree pour rester lisible
from PIL import Image, ImageDraw

CYAN, DARK, SHELL, SCREEN = (63, 215, 232), (14, 18, 26), (226, 229, 234), (10, 26, 34)
ORANGE, KEY, WHITE = (255, 140, 0), (74, 80, 94), (255, 255, 255)
Z = ['#######', '#######', '....##.', '...##..', '..##...', '.##....', '#######', '#######']


def letter(d, x, y, cell, color):
    for r, line in enumerate(Z):
        for c, dot in enumerate(line):
            if dot == '#':
                d.rectangle((x + c * cell, y + r * cell, x + (c + 1) * cell - 1, y + (r + 1) * cell - 1), fill=color)


def big():
    im = Image.new('RGBA', (1024, 1024))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((16, 16, 1007, 1007), 220, fill=DARK, outline=CYAN, width=28)
    d.rounded_rectangle((150, 130, 874, 894), 70, fill=SHELL)          # le boitier
    d.rectangle((150, 174, 170, 850), fill=(178, 183, 192))
    d.rounded_rectangle((196, 176, 828, 570), 36, fill=SCREEN, outline=DARK, width=14)
    letter(d, 302, 226, 40, (22, 92, 104))                             # ombre du Z
    letter(d, 290, 214, 40, CYAN)
    d.rectangle((630, 250, 760, 282), fill=(34, 74, 86))               # des lignes sur l'ecran
    d.rectangle((630, 320, 730, 352), fill=(34, 74, 86))
    d.rectangle((630, 390, 772, 422), fill=(34, 74, 86))
    for row in range(3):                                               # le clavier
        for col in range(8):
            x, y = 204 + col * 79, 610 + row * 82
            d.rounded_rectangle((x, y, x + 62, y + 60), 14, fill=ORANGE if (row, col) == (0, 0) else KEY)
    d.ellipse((600, 600, 1000, 1000), fill=ORANGE, outline=DARK, width=30)   # la pastille "installer"
    d.arc((735, 665, 865, 815), 180, 360, fill=WHITE, width=34)        # le cadenas
    d.rectangle((735, 738, 768, 790), fill=WHITE)
    d.rectangle((832, 738, 865, 790), fill=WHITE)
    d.rounded_rectangle((705, 775, 895, 905), 24, fill=WHITE)
    return im


def small():
    im = Image.new('RGBA', (256, 256))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((4, 4, 251, 251), 56, fill=DARK, outline=CYAN, width=14)
    letter(d, 44, 40, 24, CYAN)
    d.ellipse((140, 140, 250, 250), fill=ORANGE, outline=DARK, width=8)
    d.arc((174, 158, 216, 208), 180, 360, fill=WHITE, width=11)
    d.rounded_rectangle((164, 184, 226, 228), 8, fill=WHITE)
    return im


large, tiny = big(), small()
images = [tiny.resize((n, n), Image.LANCZOS) for n in (16, 20, 24, 32)]
images += [large.resize((n, n), Image.LANCZOS) for n in (40, 48, 64, 128, 256)]
images[-1].save('coffre.ico', sizes=[i.size for i in images], append_images=images[:-1])
