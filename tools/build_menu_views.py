"""Construit, a partir des captures du menu (captures_menu/, faites par
`python tools/capture_apps.py captures_menu --menu`) :
- documentation/screens/menu-icons/<slug>.png : l'icone de chaque dossier et application, recadree et a
  coins transparents (meme fichier que lit Zab-OS Installer, via la meme regle de nommage).
- documentation/menu-zab-os-niveaux.html : 3 blocs independants, un par niveau de profondeur, icone seule
  + nom.
- documentation/menu-zab-os-arbre.html : le meme contenu, mais en arbre (colonnes reliees par des traits),
  pour visualiser le parcours du menu d'un niveau a l'autre.
- documentation/arborescence-menu.png : la meme image, figee, pour un lien externe au README.

L'arbre du menu n'est pas redefini ici : il vient de tools/zab_menu.py (MENU, SKIPPED), deja tenu a jour
a la main a chaque application ajoutee (meme ordre, memes noms, memes dossiers que firmware/src/main.cpp).
Une nouvelle application capturee dans captures_menu/ apparait donc ici sans rien dupliquer ; il reste a
ajouter son icone de la meme facon dans installer/ZabOSInstaller.cs (MenuTree), qui tient sa propre copie
(C#, pas d'import possible depuis Python).
"""
import html
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.dont_write_bytecode = True
from zab_menu import MENU, SKIPPED  # noqa: E402

CAPTURES = ROOT / "captures_menu"
ICONS = ROOT / "documentation" / "screens" / "menu-icons"
ICONS.mkdir(parents=True, exist_ok=True)

# Bande de l'icone seule (main.cpp : PITCH=80, SIDE=68, BAND_Y=34, rayon des coins 10). Les captures
# sont deja recadrees a partir de y=34 (top=34 dans capture_apps.py) : ici l'icone est donc en haut
# (y 0 a 68), pas a son y d'origine sur l'ecran complet
ICON_BOX = (120 - 34, 0, 120 + 34, 68)
RADIUS = 10


def slug(name):
    """Meme regle que Slug() dans installer/ZabOSInstaller.cs : ne pas changer l'une sans l'autre."""
    s = name.lower().replace("&", "and").replace("'", "")
    return re.sub(r"[^a-z0-9]+", "-", s).strip("-")


def find_capture(path_names):
    folder = CAPTURES
    for name in path_names[:-1]:
        folder = folder / name
    matches = list(folder.glob(f"*- {path_names[-1]}.png"))
    return matches[0] if matches else None


def roundedMask(size, radius):
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, size[0] - 1, size[1] - 1], radius=radius, fill=255)
    return mask


ICON_MASK = roundedMask((68, 68), RADIUS)

# ---------------------------------------------------------------- collecte + icones (coins transparents)
nodes = []  # liste de dicts, un par entree, dans l'ordre du menu (parcours en profondeur)
missing = []  # applications/dossiers sans capture retrouvee (a signaler, jamais a deviner)


def collect(entries, path_names, depth, parent):
    for entry in entries:
        name, children = entry if isinstance(entry, tuple) else (entry, None)
        if name in SKIPPED and children is None:
            continue
        path = path_names + [name]
        cap = find_capture(path)
        icon_rel = None
        if cap:
            dest = ICONS / f"{slug('-'.join(path))}.png"
            with Image.open(cap) as im:
                icon = im.crop(ICON_BOX).convert("RGBA")
            icon.putalpha(ICON_MASK)
            icon.save(dest)
            icon_rel = f"screens/menu-icons/{dest.name}"
        else:
            missing.append(" / ".join(path))
        node = {"name": name, "path": path, "depth": depth, "icon": icon_rel, "parent": parent,
                "children": []}
        nodes.append(node)
        if parent is not None:
            parent["children"].append(node)
        if children:
            collect(children, path, depth + 1, node)


collect(MENU, [], 0, None)
depths = max(n["depth"] for n in nodes) + 1
levels = [[n for n in nodes if n["depth"] == d] for d in range(depths)]

if missing:
    print("Pas de capture pour (verifier captures_menu/, ou application absente du menu reel) :")
    for m in missing:
        print(" ", m)

# ---------------------------------------------------------------- 1) 3 blocs independants (grille)
LEVEL_NAMES = ["Niveau 1 (racine)", "Niveau 2", "Niveau 3"]
blocks = []
for d, items in enumerate(levels):
    cells = []
    for n in items:
        label = " / ".join(n["path"])
        img = (f'<img src="{n["icon"]}" width="68" height="68" loading="lazy" alt="" title="{html.escape(label)}">'
               if n["icon"] else '<div class="noicon" title="' + html.escape(label) + '"></div>')
        cells.append(f'<div class="cell">{img}<span>{html.escape(n["name"])}</span></div>')
    blocks.append(
        f'<article><h2>{LEVEL_NAMES[d]}</h2><p class="count">{len(items)} entrees</p>'
        f'<div class="row">{"".join(cells)}</div></article>'
    )

niveaux_html = f"""<!DOCTYPE html>
<html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>zab-os : le menu par niveau</title>
<style>
:root{{--bg:#f6f6f3;--card:#fff;--ink:#1c1d1a;--soft:#62655c;--line:#cfd1c8;--accent:#2f6b3f}}
@media (prefers-color-scheme:dark){{:root{{--bg:#141512;--card:#1d1f1a;--ink:#e9eae4;--soft:#a2a698;--line:#3b3f34;--accent:#8fd19e}}}}
body{{margin:0;background:var(--bg);color:var(--ink);font:14px/1.4 system-ui,sans-serif}}
main{{max-width:1500px;margin:auto;padding:24px 20px 60px}}
h1{{margin:0;font-size:26px}}
p.lead{{color:var(--soft);margin:4px 0 28px}}
h2{{font-size:18px;color:var(--accent);margin:0 0 2px}}
p.count{{color:var(--soft);font-size:12px;margin:0 0 14px}}
article{{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:20px;margin-bottom:36px;
  box-shadow:0 1px 3px rgba(0,0,0,.06)}}
.row{{display:flex;flex-wrap:wrap;gap:10px 12px}}
.cell{{width:78px;text-align:center}}
.cell img{{display:block;image-rendering:pixelated}}
.cell .noicon{{width:68px;height:68px;border:1px dashed var(--line);border-radius:10px;background:repeating-linear-gradient(45deg,transparent,transparent 6px,var(--line) 6px,var(--line) 7px)}}
.cell span{{display:block;font-size:11px;margin-top:3px;line-height:1.2;word-break:break-word}}
</style></head><body><main>
<h1>zab-os : le menu par niveau</h1>
<p class="lead">Trois blocs independants, un par niveau de profondeur du menu ; icone seule (coins transparents) et nom.</p>
{"".join(blocks)}
</main></body></html>
"""
(ROOT / "documentation" / "menu-zab-os-niveaux.html").write_text(niveaux_html, encoding="utf-8")

# ---------------------------------------------------------------- 2) arbre (colonnes reliees)
ROW_H = 62
ICON_S = 40
COL_W = 190
MARGIN = 30


def assignY(entries):
    """Bas-vers-haut : une feuille prend la prochaine ligne libre ; un dossier se place au milieu de
    ses enfants. Remplit node['y'] pour chaque noeud, et renvoie la moyenne des y de "entries"."""
    ys = []
    for n in entries:
        if n["children"]:
            y = assignY(n["children"])
        else:
            y = assignY.counter * ROW_H
            assignY.counter += 1
        n["y"] = y
        ys.append(y)
    return sum(ys) / len(ys)


assignY.counter = 0
assignY(levels[0])

total_h = assignY.counter * ROW_H + MARGIN * 2
total_w = depths * COL_W + MARGIN

svg_nodes = []
svg_lines = []
for n in nodes:
    x = MARGIN + n["depth"] * COL_W
    y = MARGIN + n["y"]
    if n["parent"] is not None:
        px = MARGIN + n["parent"]["depth"] * COL_W + ICON_S
        py = MARGIN + n["parent"]["y"] + ICON_S / 2
        cx1, cx2 = px + (x - px) / 2, px + (x - px) / 2
        svg_lines.append(
            f'<path d="M{px},{py} C{cx1},{py} {cx2},{y + ICON_S / 2} {x},{y + ICON_S / 2}" '
            f'class="link"/>'
        )
    label = " / ".join(n["path"])
    img = (f'<image href="{n["icon"]}" x="{x}" y="{y}" width="{ICON_S}" height="{ICON_S}">'
           f'<title>{html.escape(label)}</title></image>'
           if n["icon"] else
           f'<rect x="{x}" y="{y}" width="{ICON_S}" height="{ICON_S}" class="noicon">'
           f'<title>{html.escape(label)}</title></rect>')
    # Le nom est sous l'icone (pas a cote) pour ne jamais passer sous un trait de liaison,
    # qui ne circule qu'entre le bord droit d'une icone et le bord gauche de la suivante
    svg_nodes.append(
        f'{img}<text x="{x + ICON_S / 2}" y="{y + ICON_S + 13}" text-anchor="middle" class="label">'
        f'{html.escape(n["name"])}</text>'
    )

arbre_svg = f"""<svg viewBox="0 0 {total_w} {total_h}" width="{total_w}" height="{total_h}"
xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink">
<style>
.link{{fill:none;stroke:#b9bcaf;stroke-width:1.5}}
.label{{font:12px system-ui,sans-serif;fill:#1c1d1a}}
.noicon{{fill:none;stroke:#b9bcaf;stroke-dasharray:3,2;rx:6}}
</style>
{"".join(svg_lines)}
{"".join(svg_nodes)}
</svg>"""

arbre_html = f"""<!DOCTYPE html>
<html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>zab-os : l'arbre du menu</title>
<style>
:root{{--bg:#f6f6f3;--card:#fff;--ink:#1c1d1a;--soft:#62655c;--line:#cfd1c8;--accent:#2f6b3f}}
@media (prefers-color-scheme:dark){{
  :root{{--bg:#141512;--card:#1d1f1a;--ink:#e9eae4;--soft:#a2a698;--line:#3b3f34;--accent:#8fd19e}}
  svg .link{{stroke:#3b3f34}} svg .label{{fill:#e9eae4}} svg .noicon{{stroke:#3b3f34}}
}}
body{{margin:0;background:var(--bg);color:var(--ink);font:14px/1.4 system-ui,sans-serif}}
header{{max-width:1500px;margin:auto;padding:24px 20px 0}}
h1{{margin:0;font-size:26px}}
p{{color:var(--soft);margin:4px 0 16px}}
.wrap{{overflow:auto;padding:0 20px 40px}}
.card{{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:16px;
  max-width:{total_w + 40}px;margin:auto}}
</style></head><body>
<header><h1>zab-os : l'arbre du menu</h1>
<p>Parcours du menu de la racine (gauche) aux applications (droite) ; chaque trait relie un dossier a son contenu.</p>
</header>
<div class="wrap"><div class="card">{arbre_svg}</div></div>
</body></html>
"""
(ROOT / "documentation" / "menu-zab-os-arbre.html").write_text(arbre_html, encoding="utf-8")

print("niveaux :", [len(x) for x in levels], "-> menu-zab-os-niveaux.html")
print("arbre :", total_w, "x", total_h, "-> menu-zab-os-arbre.html")

# ---------------------------------------------------------------- 3) image figee pour le README
FONT = ImageFont.truetype(r"C:\Windows\Fonts\segoeui.ttf", 13)
BG = (246, 246, 243, 255)
LINE = (185, 188, 175, 255)
INK = (28, 29, 26, 255)

canvas = Image.new("RGBA", (int(total_w), int(total_h)), BG)
draw = ImageDraw.Draw(canvas)


def bezier(p0, p1, p2, p3, steps=24):
    pts = []
    for i in range(steps + 1):
        t = i / steps
        mt = 1 - t
        x = mt ** 3 * p0[0] + 3 * mt ** 2 * t * p1[0] + 3 * mt * t ** 2 * p2[0] + t ** 3 * p3[0]
        y = mt ** 3 * p0[1] + 3 * mt ** 2 * t * p1[1] + 3 * mt * t ** 2 * p2[1] + t ** 3 * p3[1]
        pts.append((x, y))
    return pts


for n in nodes:
    x = MARGIN + n["depth"] * COL_W
    y = MARGIN + n["y"]
    if n["parent"] is not None:
        px = MARGIN + n["parent"]["depth"] * COL_W + ICON_S
        py = MARGIN + n["parent"]["y"] + ICON_S / 2
        cx = px + (x - px) / 2
        draw.line(bezier((px, py), (cx, py), (cx, y + ICON_S / 2), (x, y + ICON_S / 2)), fill=LINE, width=2)

for n in nodes:
    x = MARGIN + n["depth"] * COL_W
    y = MARGIN + n["y"]
    if n["icon"]:
        icon = Image.open(ROOT / "documentation" / n["icon"]).convert("RGBA").resize((ICON_S, ICON_S), Image.LANCZOS)
        canvas.alpha_composite(icon, (int(x), int(y)))
    else:
        draw.rounded_rectangle([x, y, x + ICON_S, y + ICON_S], radius=6, outline=LINE, width=1)
    w = draw.textlength(n["name"], font=FONT)
    draw.text((x + ICON_S / 2 - w / 2, y + ICON_S + 3), n["name"], font=FONT, fill=INK)

canvas.convert("RGB").save(ROOT / "documentation" / "arborescence-menu.png")
print("image figee ->", ROOT / "documentation" / "arborescence-menu.png", canvas.size)
