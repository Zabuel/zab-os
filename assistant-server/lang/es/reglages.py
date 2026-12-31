import re

ABOUT = 'Ajustes: habla más bajo.'
SOUND = r"\b(?:el |tu )?(?:volumen|sonido)\b"
LIGHT = r"\b(?:el |la )?(?:brillo|luz de la pantalla|luminosidad)\b"
RULES = [(r"\b(?:volumen|sonido) (?:a|al) (\d{1,3})", 'volume'),
         (r"\b(?:brillo|luminosidad) (?:a|al) (\d{1,3})", 'brightness'),
         (rf"\bhabla (?:un poco )?(?:m[aá]s bajo|m[aá]s flojo|m[aá]s suave|menos alto|menos fuerte|bajito)\b|"
          rf"\b(?:baja|reduce|disminuye) {SOUND}|^\W*m[aá]s bajo\W*$", 'volume=-15'),
         (rf"\bhabla (?:un poco )?(?:m[aá]s alto|m[aá]s fuerte)\b|\b(?:sube|aumenta) {SOUND}|^\W*m[aá]s (?:alto|fuerte)\W*$",
          'volume=+15'),
         (rf"\b(?:baja|reduce|disminuye) {LIGHT}|\bpantalla m[aá]s oscura\b", 'brightness=-20'),
         (rf"\b(?:sube|aumenta) {LIGHT}|\bpantalla m[aá]s (?:clara|brillante)\b", 'brightness=+20')]
DONE = 'Vale.'
