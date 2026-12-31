import re

ABOUT = 'Animaciones: un guiño, un baile.'
SAYS = {'joie': '¡Yupi!', 'surprise': '¡Oh!', 'triste': 'Snif...', 'pensif': 'Mmm, a ver.', 'fache': '¡Grrr!',
        'dodo': 'Buenas noches.', 'clin': '¡Y ya está!', 'danse': '¡Allá voy, a bailar!', 'rire': '¡Ja, ja, ja!',
        'regarde': 'Voy a echar un vistazo.', 'grimace': '¡Blblbl!', 'tournis': '¡Uy, qué mareo!', 'baille': 'Uaaaah...',
        'tout': '¡Mira todo lo que sé hacer!'}
WORDS = {'joie': r'alegr\w+|feliz|content[oa]|sonr\w+|sonrisa', 'surprise': r'sorpre\w+|sorpr[eé]nd\w+',
         'triste': r'triste|llora\w*', 'pensif': r'pensativ\w+|piensa|pensar', 'fache': r'enfad\w+|enoj\w+',
         'clin': r'gui[ñn]\w+', 'danse': r'ba[ií]l\w+', 'grimace': r'mueca', 'tournis': r'mare\w+',
         'baille': r'bostez\w+', 'rire': r'r[ií]e\w*|risa|re[ií]r', 'regarde': r'mira (?:alrededor|a la izquierda)',
         'tout': r'animaciones|emociones|muecas|expresiones|caras'}
ORDER = (r"^\W*(?:(?:vale|oye|pixel|venga|ahora|por favor)\W+)*(?:(?:puedes|podr[ií]as) )?"
         r"(?:haz(?:me)?\b|hacer\b|mu[eé]stra(?:me)?\b|ens[eé][ñn]a(?:me)?\b|s[eé] \b|ponte\b|baila\w*|r[ií]ete|re[ií]r|sonr[ií]e|"
         r"gui[ñn]a\w*|llora\w*|bosteza\w*|mira alrededor)")
ALONE = r'^\W*(baila|r[ií]ete|sonr[ií]e|piensa|gui[ñn]a|llora|bosteza)\b'
SLEEP = re.compile(r"^\W*(?:(?:vale|oye|pixel|venga|ahora|bueno)\W+)*(?:du[eé]rmete|vete a (?:dormir|la cama)|a dormir)\b|"
                   r"^\W*(?:(?:vale|pixel|venga)\W+)*(?:duerme|buenas noches|que descanses)(?:\W+(?:pixel|ya|bien|por favor))*\W*$", re.I)
VOICE = re.compile(r"\b(voz|habla)\b", re.I)
GOOD_NIGHT = 'Buenas noches...'
TOOL = 'Hace que la cara del asistente interprete una animación, cuando se lo piden.'
