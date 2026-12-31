import re

ABOUT = 'Cuentos: cuéntame un cuento para dormir.'
FOLDER = 'es'
ASKS = re.compile(r"\bcu[eé]nta(?:me|nos)? (?:un|una|el|la) (?:peque[ñn][oa] |corto |bonito |bonita )?(?:cuento|historia)\b(?! de (?:la |el )?(?:españa|francia))|"
                  r"\bcuento para dormir\b", re.I)
NIGHT = re.compile(r"\b(para dormir|antes de dormir|de buenas noches)\b", re.I)
GOOD_NIGHT = 'Buenas noches.'


def think(question, night):
    return (f'Petición: «{question}». Cuenta una historia original y dulce, en seis a ocho frases cortas, sin título.'
            + (' Es el cuento de antes de dormir: termina con calma y desea buenas noches, sin preguntar nada.' if night else ''))
