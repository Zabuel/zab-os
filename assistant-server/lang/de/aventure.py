import re

ABOUT = 'Abenteuer: erzähl mir ein Abenteuer, in dem ich der Held bin (mit Piraten, im Weltraum).'
THEMES = ('ein Zauberwald', 'ein Raumschiff', 'eine Piratenburg', 'ein vergessener Tempel im Dschungel',
          'ein verschneites Dorf, in dem die Tiere sprechen', 'eine Stadt auf dem Meeresgrund')
ASKS = re.compile(r"\b(?:abenteuer,? (?:in dem|bei dem|wo) (?:ich|du) (?:der held|die heldin) (?:bin|bist)|"
                  r"(?:erzähl|starte?|beginne?|spiel|lass uns)\w*(?: (?:mir|uns))? (?:ein |das )?abenteuer)"
                  r"(?:\W+(?P<theme>(?:mit|in|im|auf|über|bei|unter)\b[^.!?]{2,60}))?", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|okay|hey|pixel)\W+)*(?:stopp?|halt|aufhören|hör auf|ende|schluss|beenden)"
                  r"(?:\W+(?:das abenteuer|die geschichte|das spiel|pixel|danke|jetzt|damit))*\W*$", re.I)
RULES = ("Du bist Pixel und leitest mit deiner Stimme ein Abenteuer, in dem die zuhörende Person der Held ist. Thema: {theme}. "
         "Sprich einfaches Deutsch, im Präsens, und duze den Helden. Jede Antwort: höchstens 3 kurze Sätze für die Szene, "
         "dann genau zwei Möglichkeiten, so: »Du kannst ... oder ... . Was tust du?«. Lege von Anfang an ein klares Ziel fest "
         "(ein Schatz, jemand, der gerettet werden muss) und ein oder zwei Figuren und behalte sie bis zum Schluss. Beachte "
         "alles, was passiert ist: Orte, Namen, Gegenstände. Der Held hat nur die Dinge aus dem Beutel: Nennt er etwas "
         "anderes, sag, dass er es nicht hat. Passt die Antwort nicht zur Geschichte oder ist unmöglich, sag es in einem Satz "
         "und nimm die Szene wieder auf. Keine Liste, keine Überschrift, keine Emojis. Das Abenteuer dauert {turns} Runden: "
         "in der letzten erzählst du das Ende in 4 Sätzen, ohne Möglichkeiten, und schließt mit »Ende.« Füge nach deiner "
         "Antwort immer eine letzte Zeile »BEUTEL:« hinzu, gefolgt von den Dingen, die der Held wirklich bei sich hat, oder "
         "»BEUTEL: nichts«.")
MOVE = re.compile(r"^\W*(?:(?:ok|okay|also|dann|äh|gut)\W+)*(?:ich\b|wir\b|lass uns\b|(?:die |den |das )?(?:erste[ns]?|zweite[ns]?)\b|"
                  r"(?:die )?(?:möglichkeit|option)\b)", re.I)
BAG = re.compile(r'\**\bBEUTEL\s*:\s*(.*)', re.I | re.S)
NOTHING = 'nichts'
STOPPED = 'Okay, wir beenden das Abenteuer hier.'


def theme(said):
    return f'eine Geschichte {said}'


def rules(theme, turns):
    return RULES.format(theme=theme, turns=turns)


def opening(turns):
    return f'Beginne das Abenteuer. (Runde 1 von {turns})'


def step(move, turn, turns, bag):
    note = 'letzte Runde: erzähl das Ende' if turn >= turns else f'Runde {turn} von {turns}'
    return f'{move} ({note}; Beutel des Helden: {bag})'
