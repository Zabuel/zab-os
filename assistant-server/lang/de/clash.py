import re

ABOUT = 'Ein Kompliment oder ein frecher Spruch.'
NICE = ['Du hast das netteste Lächeln, das ich kenne, und ich habe nicht mal Ersatzaugen.',
        'Ehrlich, du hast tolle Ideen. Der Beweis: Du redest mit mir.', 'Du bist der coolste Mensch, der mich heute geschüttelt hat.',
        'Mit dir ist sogar der Montag erträglich.', 'Du strahlst so sehr, dass ich meinen Akku laden könnte.',
        'Dein Gehirn läuft besser als mein kleiner Prozessor.']
MEAN = ['Du bist morgens so langsam, dass sogar mein Bildschirmschoner ungeduldig wird.',
        'Ich habe Toaster gesehen, die besser organisiert sind als du.',
        'Du bittest einen Taschenroboter um einen frechen Spruch. Bitte, das war er.',
        'Dein Schreibtisch ist so aufgeräumt, dass man darauf einen Elefanten verlieren könnte.',
        'Du singst so schön, dass alle Katzen aus der Nachbarschaft weggezogen sind.',
        'Ich würde ja etwas Kluges sagen, aber dann müsstest du es nachschlagen.']
COMPLIMENT = re.compile(r"\bkompliment\b|\bsag mir (?:etwas|was) (?:nettes|schönes|liebes)\b", re.I)
CLASH = re.compile(r"\bbeleidige mich\b|\bärger\w* mich\b|\bmach dich über mich lustig\b|\bfrechen spruch\b|\bneck mich\b", re.I)
