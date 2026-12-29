"""Remplit le dossier stories/ avec les contes d'iletaitunehistoire.com, un fichier texte par histoire.

  .venv\\Scripts\\python.exe stories_fetch.py

Les contenus du site sont protégés : il autorise une seule copie, sur un seul ordinateur, pour l'usage privé
de celui qui copie. Le dossier stories/ est ignoré par git : ne pas le publier ni le partager."""
import re
import time
import urllib.request
from html.parser import HTMLParser
from pathlib import Path

import tools

SITE = 'https://www.iletaitunehistoire.com'
SHELF = '/genres/contes-et-legendes'
FOLDER = Path(__file__).with_name('stories')


class Story(HTMLParser):
    """Le titre de la page et les blocs de texte de son onglet « histoire »."""

    def __init__(self):
        super().__init__()
        self.depth = 0      # profondeur des div dans l'onglet, 0 : en dehors
        self.block = 0      # profondeur à laquelle le bloc de texte s'est ouvert
        self.heading = False
        self.title, self.text = '', []

    def handle_starttag(self, tag, attrs):
        classes = (dict(attrs).get('class') or '').split()
        if tag == 'div':
            if self.depth:
                self.depth += 1
            elif 'tab-pane' in classes and 'histoire' in classes:
                self.depth = 1
            if self.depth and not self.block and 'idocBlock' in classes:
                self.block = self.depth
        elif tag == 'title' and not self.title:
            self.heading = True
        elif tag == 'br' and self.block:
            self.text.append('\n')

    def handle_endtag(self, tag):
        if tag == 'title':
            self.heading = False
        elif tag == 'div' and self.depth:
            if self.depth == self.block:
                self.block = 0
                self.text.append('\n')
            self.depth -= 1

    def handle_data(self, data):
        if self.heading:
            self.title += data
        elif self.block:
            self.text.append(re.sub(r'\s+', ' ', data))


def page(path):
    request = urllib.request.Request(SITE + path, headers={'User-Agent': 'Mozilla/5.0'})
    with urllib.request.urlopen(request, context=tools.SECURE, timeout=30) as answer:
        return answer.read().decode('utf-8', 'replace')


def read(html):
    story = Story()
    story.feed(html)
    lines = (line.strip() for line in ''.join(story.text).split('\n'))
    title = story.title.split(' - Il était une histoire')[0]  # « Titre - Il était une histoire - IEUH »
    return ' '.join(title.split()), '\n'.join(line for line in lines if line)


def main():
    FOLDER.mkdir(exist_ok=True)
    found = sorted(set(re.findall(SHELF + r'/lire/(\w+)', page(SHELF))))
    print(f'{len(found)} contes sur la page', flush=True)
    saved = skipped = 0
    for name in found:
        target = FOLDER / f'{name}.txt'
        if target.exists():
            continue
        try:
            title, text = read(page(f'{SHELF}/lire/{name}'))
        except OSError:
            title, text = '', ''
        if title and len(text) > 300:  # la première ligne est le titre
            target.write_text(f'{title}\n{text}\n', encoding='utf-8')
            saved += 1
        else:
            skipped += 1
        time.sleep(1)  # sans bousculer le site
    print(f'{saved} enregistrés, {skipped} sans texte lisible, {len(list(FOLDER.glob("*.txt")))} dans stories/')


if __name__ == '__main__':
    main()
