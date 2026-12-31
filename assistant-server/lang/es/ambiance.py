import re

ABOUT = 'Sonidos de ambiente: pon la lluvia durante 20 minutos.'
SOUNDS = [(0, r'ruido blanco', 'el ruido blanco'), (1, r'ruido rosa', 'el ruido rosa'),
          (2, r'ruido (?:marr[oó]n|caf[eé])', 'el ruido marrón'), (3, r'lluvia', 'la lluvia'),
          (4, r'tormenta|truenos', 'la tormenta'), (5, r'olas|mar|oc[eé]ano', 'las olas'), (6, r'viento', 'el viento'),
          (7, r'hoguera|fuego|chimenea', 'la hoguera'), (8, r'ventilador', 'el ventilador')]
ANY = '|'.join(f'(?:{said})' for _, said, _ in SOUNDS)
PLAY = re.compile(rf"^\W*(?:(?:vale|oye|pixel|puedes)\W+)*(?:pon(?:me)?|poner|reproduce|activa|enciende)\s+"
                  rf"(?:(?:el|la|los|las|un|una)\s+)?(?:(?:sonido|sonidos|ruido) (?:de |del )(?:la |las |los )?)?({ANY})\b", re.I)
LIST = re.compile(r"\bqu[eé] (?:puedes poner|sonidos (?:tienes|hay|puedes poner))\b|\bqu[eé] (?:sonidos|ruidos)\W*$", re.I)
ALONE = re.compile(rf"^\W*(?:(?:el|la|los|las)\s+)?({ANY})(?: por favor)?\W*$", re.I)


def which(names):
    return f'Puedo poner: {names}. ¿Cuál quieres?'


def putting(name, duration):
    return f'Pongo {name} durante {duration}.'
