"""« Comment fonctionne ... ? » : une fiche par application du menu dans chaque langue, et les bonnes phrases.
python tests/fiches.py"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import harness as h  # noqa: E402

import lang  # noqa: E402
from skills import fiches  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
MENU = set(re.findall(r'(?:app|online)\("([^"]+)"', (ROOT / 'firmware/src/main.cpp').read_text(encoding='utf-8')))

# (phrase, fiche attendue ou None)
CASES = {
    'fr': [("Comment fonctionne l'application Sound Box ?", 'Sound Box'), ('Comment marche la boîte à sons ?', 'Sound Box'),
           ('Comment ajouter des sons à la boîte à sons ?', 'Sound Box'), ('Comment personnaliser les sons de la sound box', 'Sound Box'),
           ('Comment ajouter des histoires ?', 'Stories'), ('À quoi sert la télécommande ?', 'TV Remote'),
           ("Explique-moi l'appli niveau", 'Spirit Level'), ('Quels fichiers pour la web radio ?', 'Web Radio'),
           ('De quoi a besoin le lecteur de musique ?', 'Music Player'), ('Comment fonctionne le jeu écho ?', 'Echo'),
           ('Comment fonctionne le métronome ?', 'Metronome'), ('Comment fonctionne une voiture ?', None),
           ('Raconte-moi une histoire', None), ('Ouvre le métronome', None), ('Comment vas-tu ?', None)],
    'en': [('How does the Sound Box app work?', 'Sound Box'), ('How do I add stories?', 'Stories'),
           ('What files does the web radio need?', 'Web Radio'), ('Explain the metronome', 'Metronome'),
           ('How does a car work?', None), ('Tell me a story', None)],
    'es': [('¿Cómo funciona la aplicación Sound Box?', 'Sound Box'), ('¿Cómo añadir cuentos?', 'Stories'),
           ('¿Para qué sirve el metrónomo?', 'Metronome'), ('Cuéntame un cuento', None)],
    'de': [('Wie funktioniert die Sound Box App?', 'Sound Box'), ('Wie füge ich Geschichten hinzu?', 'Stories'),
           ('Wozu dient das Metronom?', 'Metronome'), ('Erzähl mir eine Geschichte', None)],
    'ja': [('サウンドボックスの使い方', 'Sound Box'), ('お話の追加方法', 'Stories'), ('メトロノームはどうやって使うの', 'Metronome'),
           ('お話を聞かせて', None)],
}

failures = 0
for code, cases in CASES.items():
    lang.use(code)
    cards = lang.of(fiches.__name__).CARDS
    for missing in sorted((MENU | {'Stories'}) - set(cards)):
        print(f'{code} : fiche absente : {missing}')
        failures += 1
    for extra in sorted(set(cards) - MENU - {'Stories'}):
        print(f'{code} : fiche sans application : {extra}')
        failures += 1
    for said, wanted in cases:
        result = fiches.handle(lang.normalize(said), {})
        got = next((name for name, card in cards.items() if result and card == result.reply), None)
        if got != wanted:
            print(f'{code} : « {said} » -> {got}, attendu {wanted}')
            failures += 1
        # La phrase complète passe aussi par toutes les skills
        if wanted:
            h.reset()
            lang.use(code)
            whole = h.skills.handle(said, {'timer': 0})
            if not whole or whole.reply != cards[wanted]:
                print(f'{code} : « {said} » est prise par une autre skill : {whole and whole.reply[:60]}')
                failures += 1
print(len(MENU), 'applications ;', failures, 'échec(s)')
sys.exit(1 if failures else 0)
