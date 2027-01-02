"""Phrases espagnoles et ce qu'on attend (tests/langue.py es, tests/voix.py es)."""

NOTHING = None  # aucune skill : c'est le modèle qui répond
HEY = 'Hola'

CASES = [[case] for case in [
    ('Pon un temporizador de 5 minutos', 'timer=300;'), ('Temporizador de veinte minutos', 'timer=1200;'),
    ('Avísame en una hora y media', 'timer=5400;'), ('Temporizador de media hora', 'timer=1800;'),
    ('Despiértame en 20 minutos', 'timer=1200;'), ('Cancela el temporizador', 'cancelado', {'timer': 125}),
    ('¿Cuánto queda?', 'Quedan 2 minutos y 5 segundos', {'timer': 125}),
    ('Abre el metrónomo', 'order=app=Metronome'), ('Pon la radio', 'order=app=Web Radio'),
    ('Abre la calculadora', 'order=app=Calculator'), ('Muéstrame el tiempo', 'order=app=Weather'),
    ('Habla más bajo', 'volume=-15'), ('Más fuerte', 'volume=+15'), ('Volumen a 40', 'volume=40'),
    ('Baja el brillo', 'brightness=-20'), ('Habla como un robot', 'Modo robot'), ('Voz de ogro', 'ogro'),
    ('Voz normal', 'de siempre'), ('Habla más rápido', 'rápido'), ('Habla más despacio', 'despacio'),
    ('Muéstrame tus animaciones', 'play=joie,'), ('Guiña un ojo', 'play=clin'), ('Baila', 'play=danse'),
    ('Haz una mueca', 'play=grimace'), ('Duérmete', 'play=sommeil'), ('Buenas noches Pixel', 'play=sommeil'),
    ('Eructa', 'play==rot'), ('Tírate un pedo', 'play==pet'), ('Cuéntame un chiste', 'play=rire'),
    ('Dime un cumplido', 'play=clin'), ('Métete conmigo', 'play=rire'),
    ('¿Cuánto es 12 más 30 por 2?', 'Son 72.'), ('15 por ciento de 80', 'Son 12.'),
    ('100 dividido entre 0', 'dividir entre cero'), ('5 kilómetros en millas', '3,11 millas'),
    ('20 grados centígrados a fahrenheit', '68 grados Fahrenheit'), ('¿Cara o cruz?', 'ha salido'),
    ('Tira un dado', 'El dado rueda'), ('¿Debería acostarme ya?', 'suspense|clin'),
    ('Añade leche y huevos a la lista', 'Añadido: leche, huevos.'),
    ('Quita el pan de la lista', 'Tachado', {'courses': 'Pan\nLeche\n'}), ('Vacía la lista', 'vacía'),
    ('¿Qué hay en mi lista de la compra?', 'En tu lista'), ('Anota que la reunión es el jueves', 'order=note='),
    ('Toma nota: llamar al fontanero', 'order=note='), ('Lee mis notas', 'order=read=notes'),
    ('¿Dónde está la torre Eiffel?', NOTHING),
    ('Recuérdame a las 7 de la tarde sacar al perro', 'Anotado: sacar al perro, a las 7 de la tarde.'),
    ('Recuérdame mañana a las 8 y media llamar a Pablo', 'llamar a Pablo, mañana a las 8:30 de la mañana.'),
    ('Recuérdame a las tres llamar a Pablo', 'llamar a Pablo, a las 3 de la tarde.'),
    ('Recuérdame esta noche a las 9 tomar la pastilla', 'tomar la pastilla, a las 9 de la noche.'),
    ('¿Cuáles son mis recordatorios?', 'ningún recordatorio'), ('Borra mis recordatorios', 'más'),
    ('Despiértame a las 7', 'app=Alarm;420'), ('Despiértame a las siete y media', 'app=Alarm;450'),
    ('Pon una alarma a las nueve menos cuarto', 'app=Alarm;525'), ('Despiértame a las 7 de la tarde', 'app=Alarm;1140'),
    ('Pon una alarma', 'qué hora'),
    ('¿Qué tengo mañana?', '12 de marzo'), ('¿Qué tengo esta semana?', 'semana'), ('Mi agenda del mes que viene', 'mes que viene'),
    ('¿Cuándo es el cumpleaños de María?', 'abril'), ('¿Cuándo es el dentista?', 'Dentista'),
    ('Recuerda el cumpleaños de Pablo el 3 de marzo', 'Pablo'),
    ('Apunta dentista el doce de abril a las ocho y cuarto', 'event=2026-04-12;08:15;0;Dentista'),
    ('Añade fontanero el 31 a las 3 al calendario', 'event=2026-03-31;15:00;0;Fontanero'),
    ('Borra el dentista del calendario', 'order=unevent='),
    ('Pon la lluvia durante 20 minutos', 'app=Relax;3;20'), ('Pon las olas', 'app=Relax;5;30'),
    ('Ejercicio de respiración', 'play==respire'), ('¿Qué sabes hacer?', 'Esto es lo que sé hacer'),
    ('Sincroniza mi calendario de Google', 'sync=google'), ('¿Qué hay en la tele esta noche?', NOTHING),
    ('Dame el resumen del día', 'think=Da el resumen'), ('Mi horóscopo de leo', 'think=Aquí tienes'),
    ('¿Cómo se dice gracias en japonés?', 'think=Traduce «gracias»'), ('Cuéntame un cuento', 'think=Petición'),
    ('Cuéntame un cuento para dormir', 'play=sommeil'), ('Haz de intérprete', 'Dime el idioma'),
    ('Intérprete francés', 'español y el francés'),
    # Des questions ordinaires
    ('¿Por qué el cielo es azul?', NOTHING), ('Hola', NOTHING), ('¿Qué hora es?', NOTHING),
    ('¿Qué opinas de los robots?', NOTHING), ('¿Por qué bostezamos?', NOTHING), ('¿Por qué llora la gente?', NOTHING),
    ('¿Qué hay en las noticias hoy?', NOTHING), ('¿Qué hay de cena esta noche?', NOTHING), ('¿Los perros sueñan?', NOTHING),
    ('¿Cuánto dura un maratón?', NOTHING), ('¿Qué sonido hace un gato?', NOTHING), ('¿Estás triste?', NOTHING),
    ('¿Cómo se hace el arroz?', NOTHING), ('Por la mañana hace frío', NOTHING),
]]
CASES += [
    [('Juguemos a piedra papel o tijera', 'Te toca'), ('piedra', 'play=suspense')],
    [('Adivina el número', 'entre 1 y 100'), ('cincuenta', 'follow'), ('stop', 'El número era')],
    [('Recuerda que el coche está en la planta 2', 'recordaré'), ('¿Dónde está el coche?', 'planta 2'),
     ('¿Qué recuerdas?', 'planta 2'), ('Olvida el coche', 'Olvidado')],
    [('Qué sonidos tienes', 'Puedo poner'), ('la lluvia', 'app=Relax;3;')],
    [('Inicia un pomodoro', '25 minutos'), ('¿Cuánto queda del pomodoro?', 'de trabajo'),
     ('Para el pomodoro', 'detenido'), ('Para el pomodoro', 'No hay ningún pomodoro')],
]

CALENDAR = ('1;2026-03-12;14:30;0;Dentista\n2;2026-04-03;;1;Cumpleaños de María\n'
            '3;2026-03-20;09:00;0;Reunión escolar\n4;2026-05-02;;0;Mercadillo')
RPS = ('Juguemos a piedra papel o tijera', 'piedra papel tijera', ['piedra', 'papel', 'tijera'], 'qué buen día')
GUESS = ('Adivina el número', 'un número', ['cincuenta', 'veintiuno', '42'], 'quizás')
POMODORO = (['sí', 'no'], 'qué día tan largo')
ADVENTURE = ('Cuéntame una aventura de piratas', ['Abro la puerta', 'la segunda', 'stop'], 'hace buen tiempo')
SAID = ['Pon un temporizador de 5 minutos', 'Duérmete', 'Abre el metrónomo', 'Despiértame a las 7', 'Muéstrame tus animaciones',
        'Qué sabes hacer', 'Piedra papel o tijera', 'Adivina el número', 'Tira un dado', 'Cara o cruz', 'Cuéntame un chiste',
        'Mi horóscopo', 'Recuérdame a las 7 de la tarde', 'Añade leche a la lista', 'Inicia un pomodoro', 'Habla más bajo',
        '15 por ciento de 80', 'Cuéntame un cuento', 'Pon la lluvia 20 minutos', 'Ejercicio de respiración', 'Lee mis notas',
        'Intérprete francés', 'Habla como un robot', 'Voz normal', 'Dame el resumen del día', 'Eructa',
        'Qué tengo mañana', 'Recuérdame a las tres llamar a Pablo', 'Despiértame a las siete y media']

# Les exemples affichés par le Cardputer (firmware/i18n/assistant.txt)
SCREEN = ['Temporizador de 5 minutos', 'Duérmete', 'Abre el metrónomo', 'Despiértame a las 7', 'Muestra tus animaciones', 'Qué sabes hacer', 'Piedra papel o tijera', 'Adivina el número', 'Debería...', 'Tira un dado', 'Cara o cruz', 'Cuéntame un chiste', 'Mi horóscopo', 'Eructa', 'Recuérdame a las 7', 'Añade leche a la lista', 'Traduce hola al griego', 'Inicia un pomodoro', 'Anota que...', 'Recuerda que...', 'Dónde está el coche', 'Dame el resumen', 'Habla más bajo', '15 por ciento de 80', 'Cuéntame un cuento', 'Pon la lluvia 20 minutos', 'Qué sonidos tienes ?', 'Ejercicio de respiración', 'Qué tengo mañana ?', 'Recuerda el cumpleaños...', 'Lee mis notas', 'Intérprete francés', 'Habla como un robot', 'Voz normal', 'Dime un cumplido', 'Qué tiempo hace', 'Quién es...', 'Busca en internet', 'Las noticias']

# Cas trouvés à la relecture : heures, durées, mots courants, questions ordinaires
CASES += [[case] for case in [
    ('Despiértame a las 7 y 20', 'app=Alarm;440'), ('Despiértame a las ocho y veinte', 'app=Alarm;500'),
    ('Despiértame a las 8 menos diez', 'app=Alarm;470'), ('Despiértame a las 12 de la noche', 'app=Alarm;0'),
    ('Despiértame a las 2 de la noche', 'app=Alarm;120'), ('Despiértame a las 5', 'las 5 de la madrugada'),
    ('Temporizador de una hora y cuarto', 'timer=4500;'), ('Inicia un pomodoro para estudiar', '25 minutos'),
    ('¿Qué día es hoy?', NOTHING), ('¿Qué tengo que hacer para dormir mejor?', NOTHING), ('¿Qué tenemos para cenar?', NOTHING),
]]
SCREEN_MODEL = ['Anota que...', 'Recuerda que...', 'Dónde está el coche', 'Qué tiempo hace', 'Quién es...', 'Busca en internet',
                'Las noticias']
OPEN = 'Abre'

# Tel que la reconnaissance vocale l'a écrit
CASES += [[case] for case in [('Interpreta francés', 'español y el francés')]]

# Caractères
CASES += [[case] for case in [('Sé gruñón', 'gruñón'), ('Pixel, ponte pirata', 'pirata'), ('Habla como un mayordomo', 'servicio'), ('Sé grosero', 'formalidades'), ('Modo entrenador', 'campeón'), ('Sé técnico', 'léxico'), ('Vuelve a ser normal', 'de siempre'), ('¿Qué es un mayordomo?', None), ('Explícame esta técnica', None)]]

# les flux de l'appli News
CASES += [[('Lee mis noticias', 'order=app=News;read')]]
