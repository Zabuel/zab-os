import re

ABOUT = 'Respiración guiada: un ejercicio de respiración.'
ASKS = re.compile(r"\b(?:ejercicio|sesi[oó]n) de respiraci[oó]n\b|\brespiraci[oó]n guiada\b|\bcoherencia card[ií]aca\b|"
                  r"\bay[uú]dame a (?:respirar|calmarme|relajarme)\b", re.I)
START = 'Respiramos juntos. Sigue mi cara.'
BEATS = ['Toma', 'dos', 'tres', 'cuatro', 'cinco', 'Suelta', 'dos', 'tres', 'cuatro', 'cinco']
END = 'Muy bien. Respira con normalidad.'
ANNOUNCE = 'Respiramos juntos.'
