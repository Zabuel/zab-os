"""Volume et luminosité du Cardputer, à la voix."""
import re

from . import Result

ABOUT = 'Réglages : parle moins fort.'
SOUND = r"\b(?:le |du |ton )?(?:son|volume)\b"
LIGHT = r"\b(?:la |de )?(?:luminosité|lumière de l'écran)\b"
RULES = [(rf"\b(?:volume|son) (?:à|a) (\d{{1,3}})", 'volume'),
         (rf"\bluminosité (?:à|a) (\d{{1,3}})", 'brightness'),
         (rf"\bparle[rsz]? (?:un peu )?(?:moins fort|plus doucement|moins haut|plus bas|doucement)\b|"
          rf"\b(?:baisse[rsz]?|diminue[rsz]?) {SOUND}|^\W*moins fort\W*$", 'volume=-15'),
         (rf"\bparle[rsz]? (?:un peu )?(?:plus fort|plus haut)\b|\b(?:monte[rsz]?|augmente[rsz]?) {SOUND}|^\W*plus fort\W*$",
          'volume=+15'),
         (rf"\b(?:baisse[rsz]?|diminue[rsz]?) {LIGHT}|\bécran (?:moins lumineux|plus sombre)\b", 'brightness=-20'),
         (rf"\b(?:monte[rsz]?|augmente[rsz]?) {LIGHT}|\bécran (?:plus lumineux|plus clair)\b", 'brightness=+20')]


def handle(question, state):
    text = question.lower().replace('’', "'")
    for pattern, order in RULES:
        found = re.search(pattern, text)
        if found:
            if '=' not in order:
                order = f'{order}={min(int(found[1]), 100)}'
            return Result("D'accord.", 'joie', order=order)
