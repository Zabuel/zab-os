import re

ABOUT = 'Mémoire : retiens que la voiture est au niveau 2.'
KEEP = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*(?:retiens|retient|retenez|souviens[- ]toi|rappelle[- ]toi|mémorise)"
                  r"(?:\s+bien)?\s+(?:que |qu'|: ?)\s*(.+)$", re.I)
WHERE = re.compile(r"\b(?:où (?:est|sont|se trouvent?|ai[- ]je (?:mis|rangé|garé|laissé|posé)|j'ai (?:mis|rangé|garé|laissé|posé)|"
                   r"est[- ]ce que j'ai (?:mis|rangé|garé|laissé|posé))|(?:c'est )?quel(?:le)? (?:est|était))\s+(.+)", re.I)
ALL = re.compile(r"qu'?est[- ]ce que tu (?:as retenu|retiens)|qu'as[- ]tu retenu|\bce que tu as retenu", re.I)
FORGET = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*oublie\s+(.+)$", re.I)
SMALL = {'le', 'la', 'les', 'l', 'mon', 'ma', 'mes', 'un', 'une', 'des', 'du', 'de', 'd', 'je', 'j', 'que', 'est', 'sont',
         'il', 'elle', 'donc', 'deja', 'ou', 'en', 'au', 'aux', 'ai', 'as'}
VERB = re.compile(r"\b(est|sont|se trouvent?)\b", re.I)
# « oublie tout »
EVERYTHING = re.compile(r'tout( ce que .*)?\W*', re.I)
KEPT, NOTHING, ALL_GONE, GONE = ("D'accord, je m'en souviendrai.", "Je n'ai rien retenu pour l'instant.",
                                 "C'est fait, j'ai tout oublié.", "C'est oublié.")


def recall(facts):
    return "J'ai retenu : " + ' ; '.join(facts) + '.'


def told(fact):
    return f"Tu m'as dit : {fact}."
