import re

ABOUT = 'Memoria: recuerda que el coche está en la planta 2.'
KEEP = re.compile(r"^\W*(?:(?:vale|oye|pixel|por favor)\W+)*(?:recuerda|acu[eé]rdate de|memoriza|no olvides|ten en cuenta)"
                  r"(?:\s+que\s+|\s*:\s*)(.+)$", re.I)
WHERE = re.compile(r"\b(?:d[oó]nde (?:est[aá]n?|he (?:puesto|dejado|aparcado|guardado)|puse|dej[eé]|aparqu[eé]|guard[eé])|"
                   r"cu[aá]l (?:es|era))\s+(.+)", re.I)
ALL = re.compile(r"\bqu[eé] (?:recuerdas|has memorizado|te he (?:dicho|pedido) que recuerdes)\b", re.I)
FORGET = re.compile(r"^\W*(?:(?:vale|oye|pixel|por favor)\W+)*olvida(?:te de)?\s+(.+)$", re.I)
SMALL = {'el', 'la', 'los', 'las', 'mi', 'mis', 'un', 'una', 'de', 'del', 'que', 'yo', 'en', 'al', 'a', 'he', 'lo'}
VERB = re.compile(r"\b(est[aá]n?|es|son)\b", re.I)
EVERYTHING = re.compile(r"(?:todo|lo todo)\b.*", re.I)
KEPT, NOTHING, ALL_GONE, GONE = ('Vale, lo recordaré.', 'Todavía no he memorizado nada.', 'Hecho, lo he olvidado todo.',
                                 'Olvidado.')


def recall(facts):
    return 'Recuerdo esto: ' + ' ; '.join(facts) + '.'


def told(fact):
    return f'Me dijiste: {fact}.'
