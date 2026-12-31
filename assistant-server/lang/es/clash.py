import re

ABOUT = 'Un piropo o una pulla.'
NICE = ['Tienes la sonrisa más simpática que conozco, y eso que yo no tengo ojos de repuesto.',
        'De verdad, tienes muy buenas ideas. La prueba: hablas conmigo.',
        'Eres la persona más genial que me ha sacudido hoy.', 'Contigo, hasta los lunes se soportan.',
        'Brillas tanto que podría recargar mi batería.', 'Tu cerebro va mejor que mi pequeño procesador.']
MEAN = ['Eres tan lento por la mañana que hasta mi salvapantallas se impacienta.',
        'He visto tostadoras más organizadas que tú.', 'Le pides una pulla a un robot de bolsillo. Pues esa es la pulla.',
        'Tu mesa está tan ordenada que se podría perder un elefante.', 'Cantas tan bien que los gatos del barrio se han mudado.',
        'Te diría algo inteligente, pero igual tendrías que buscarlo en internet.']
COMPLIMENT = re.compile(r"\b(?:piropos?|cumplidos?|halagos?)\b|\bdime algo (?:bonito|amable)\b", re.I)
CLASH = re.compile(r"\bm[eé]tete conmigo\b|\bins[uú]ltame\b|\bb[uú]rlate de m[ií]\b|\bpulla\b|\bchinchame\b", re.I)
