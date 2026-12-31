import re

ABOUT = 'Google Kalender: synchronisiere meinen Google Kalender.'
VERB = r"\b(?:synchronisier\w*|importier\w*|aktualisier\w*|hol\w*)\b"
WHAT = r"\b(?:google|kalender|terminplan)\b"
ASKS = re.compile(rf"{VERB}.*{WHAT}|\bgoogle.*\bsynchronisier\w*", re.I)
NOTE = re.compile(r"\b(notiere?|merke? dir|erinnere?)\b", re.I)
GOING = 'Ich hole deine Termine von Google.'
ERRORS = {'address': 'Ich habe die Adresse deines Kalenders nicht bekommen. Füge sie am PC ein und frag mich noch einmal.',
          'refused': 'Google lehnt diese Adresse ab. Frag mich noch einmal, um eine neue einzufügen.',
          'internet': 'Ich kann deinen Google Kalender nicht lesen.',
          'library': 'Auf dem PC fehlt eine Bibliothek: Führe install punkt bat noch einmal aus.',
          'card': 'Ich konnte den Kalender nicht auf die Karte schreiben.',
          'pc': 'Ich habe nicht alle Termine bekommen.'}
ADDRESS = 'Ich habe am PC ein Fenster geöffnet: Füge dort die geheime Adresse deines Kalenders ein und speichere.'


def received(count):
    return f'Ich habe {count} Termine bekommen. Ich trage sie in deinen Kalender ein.'


def done(shown, left):
    more = f' {left} weit entfernte Termine passten nicht mehr.' if left else ''
    return f'Synchronisiert: {shown} Google-Termine sind in der Kalender-App zu sehen.{more}'
