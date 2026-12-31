import re

ABOUT = 'Manual: cómo funciona la caja de sonidos, cómo añadir cuentos.'
ASKS = re.compile(
    r"(?:¿)?(?:cómo (?:funcionan?|se (?:usa|utiliza|personaliza|añade|cambia)n?|(?:puedo )?(?:usar|utilizar|personalizar|añadir|cambiar))|"
    r"para qué sirve|explícame|qué necesita|qué archivos (?:necesita|hacen falta para))"
    r"\s*(.+?)\W*$")
BEFORE, AFTER = r"(?<![\w-])", r"(?=\s*$)"
APP = re.compile(r"\b(app|aplicación|juego)\b")
GENERIC = re.compile(r"ratón|nivel|eco|música|tiempo|teclado|dados|transferencia|carga|notas|fondo|radio|alarma|coche|mando|reflejos|bomba")
MORE = [('Language', r'idioma|cambio de idioma'), ('Wallpaper', r'fondos? de pantalla|wallpaper'),
        ('Assistant', r'asistente|pixel'), ('Stories', r'(?:cuentos?|historias?)(?: para dormir)?')]
CARDS = {
    'Web Radio': "La radio web pone emisoras de internet. Sus listas son los archivos zab-radio-nombre.json de /zab/radio en la tarjeta. Para añadir una, copia un archivo y pon de cada emisora el nombre y la dirección http, 64 kilobits como máximo.",
    'Music Player': "El reproductor toca MP3, FLAC y MIDI de la carpeta que elijas con L. Copia tus canciones en la tarjeta. Para MIDI, añade un banco de sonidos sf2 de unos 3 megas en /zab/soundfont.",
    'Voice Memo': "La grabadora graba con R, y L abre la lista para oír o borrar. No hay que preparar nada: las notas son WAV en /zab/notes.",
    'Sound Meter': "El sonómetro muestra el nivel del micrófono con mínimo y máximo. Arriba y abajo ajustan la ganancia, izquierda y derecha la calibración. No necesita archivos.",
    'Morse': "Escribe un mensaje y pulsa Enter: suena en morse, con LED y pantalla. Izquierda y derecha cambian la velocidad. No necesita archivos.",
    'Sound Box': "La caja de sonidos toca un sonido por tecla. Lee los WAV de 16 bits de /zab/soundbox. El principio del nombre da la tecla: «a - Sirena.wav» para la A, o «space - Bocina.wav» para el espacio. Cambia o añade los tuyos.",
    'Moo Box': "La caja de mugidos suena al girarla un cuarto de vuelta. Lee cow.wav, duck.wav y pig.wav en /zab/moobox. Cámbialos por tus WAV de 16 bits, mejor mono, con los mismos nombres.",
    'Guitar Tuner': "El afinador escucha el micrófono y muestra la nota, baja, afinada o alta. Toca una cuerda cada vez. No necesita archivos.",
    'Metronome': "El metrónomo va de 30 a 260 pulsos por minuto: izquierda y derecha cambian el tempo, P pausa. No necesita archivos.",
    'Relax': "Relax calcula sonidos tranquilos: lluvia, tormenta, olas, viento, hoguera y ruidos. Izquierda y derecha cambian, T fija la parada automática. No necesita archivos.",
    'Car Travel': "Un viaje en coche al azar para escuchar. Los sonidos de ambiente son los WAV de /zab/car: sin ellos simplemente faltan. Puedes cambiarlos con los mismos nombres. Los viajes guardados van a /zab/car/trips.",
    'Fireworks': "Fuegos artificiales sobre la ciudad. Espacio lanza un cohete y J las fuentes. No necesita archivos.",
    'Spirit Level': "La burbuja sube hacia el lado más alto. Enter toma la posición actual como referencia. No necesita archivos.",
    'TV Remote': "Un mando de televisión por infrarrojos. Cada tele es un archivo json en /zab/remote, dos modelos TCL se crean solos. Para la tuya, copia uno y cambia el nombre, el protocolo rca o nec, la dirección y los códigos.",
    'Keyboard': "El Cardputer es el teclado de un PC o un teléfono, por USB o Bluetooth como ZAB Input. Fn y L cambian la distribución. No necesita archivos.",
    'Air Mouse': "Un ratón por USB o Bluetooth: inclina el Cardputer para mover el puntero, o deja que se mueva solo para que el PC no se duerma. M cambia de modo. No necesita archivos.",
    'ShortCut': "Atajos para el PC por USB o Bluetooth: reproducción, volumen, micrófono, bloqueo, captura y diapositivas. No necesita archivos.",
    'Gamepad': "El Cardputer es un mando por USB o Bluetooth, e inclinarlo mueve la palanca. Algunos juegos piden una asignación, con Steam por ejemplo. No necesita archivos.",
    'QR Code': "Muestra un código QR de un texto, un enlace o un wifi guardado, tras el PIN. No necesita archivos: los últimos textos quedan en /zab/config.",
    'Notepad': "Notas de texto en /zab/notepad. N crea una. También puedes escribir archivos txt en el PC y copiarlos ahí.",
    'Calculator': "La calculadora resuelve lo que escribas, con paréntesis, potencias y raíces. No necesita archivos.",
    'Converter': "Convierte longitudes, pesos, temperaturas, monedas y más. Los cambios llegan de internet por wifi, R los actualiza. No necesita archivos.",
    'Dice': "De 1 a 6 dados: arriba y abajo el número, Enter o Espacio lanzan. No necesita archivos.",
    'PassBomb': "Arde una mecha secreta: pasaos el Cardputer, pierde quien lo tenga al explotar. Fn y Opt ajustan la duración. La explosión usa los sonidos de /zab/soundbox si están.",
    'Marble Maze': "Inclina para llevar la canica a la casilla a cuadros sin caer en los agujeros. Si /zab/soundbox tiene el sonido «Magic», suena al llegar.",
    'Tightrope': "Inclina a un lado u otro para que el funambulista no caiga. Si /zab/soundbox tiene «Sad trombone», suena al caer.",
    'Brick Breaker': "Diez niveles de rompeladrillos: flechas, Ctrl, Espacio o inclinar mueven la pala, con premios que caen. No necesita archivos.",
    'Echo': "Repite la serie de colores o letras, cada vez más larga. No necesita archivos.",
    'Vocalize': "Escucha notas y cántalas: recibes una nota sobre 20. No necesita archivos.",
    'Reflex Duel': "Dos jugadores, con Ctrl y Espacio: el primero tras la señal puntúa, salir antes regala el punto. No necesita archivos.",
    'Word Rain': "Caen palabras: escríbelas antes de que toquen el suelo. Tres velocidades, sin archivos.",
    'Alarm': "Pon la hora y pulsa Enter. Deja el Cardputer encendido en esta aplicación. Toma la hora de internet. No necesita archivos.",
    'Countdown': "Las flechas fijan la duración, Enter empieza y suena al final. No necesita archivos.",
    'Stopwatch': "Enter arranca y para, Espacio anota un tiempo, L los muestra. No necesita archivos.",
    'Pomodoro': "Sesiones de 50, 25, 10 o 5 minutos con las teclas 1 a 4, y Enter. No necesita archivos.",
    'World Clock': "La hora en el mundo: izquierda y derecha cambian de país, arriba y abajo de continente. Necesita wifi.",
    'Days Left': "Cuenta los días hasta tus citas: L abre la lista, N añade. Se guardan en /zab/config/zab-days.json.",
    'Calendar': "Muestra el mes y tus citas, guardadas en /zab/config/zab-calendar.json. Puedes dictármelas o sincronizar Google Calendar.",
    'Language': "Language, en el menú System, elige el idioma de zab-os y el mío: francés, inglés, español, alemán o japonés.",
    'Wallpaper': "Wallpaper, en el menú System, elige el fondo: izquierda y derecha para ver, Enter para guardar. Vienen incluidos, no hay archivos que añadir.",
    'Wi-Fi Setup': "Wi-Fi Setup guarda tus redes, protegidas con un PIN, en /zab/config: no edites ese archivo a mano.",
    'Wi-Fi Transfer': "Muestra una dirección y un código: ábrela en un navegador de la misma red, usuario zab, para enviar o recibir archivos de la tarjeta.",
    'USB Drive': "Muestra la tarjeta SD al PC como una memoria USB. Expúlsala antes de salir.",
    'Charge': "El modo de carga apaga el wifi y la pantalla para cargar antes. Conecta el cable, interruptor en ON.",
    'Weather': "El tiempo de hoy y de los tres días siguientes. Necesita wifi. S añade una ciudad, guardada en /zab/config.",
    'Assistant': "Funciono con el servidor de tu PC: ejecuta start.bat en assistant-server, en la misma red. Mantén R para hablarme. En la tarjeta necesito /zab/assistant, con el código que escribe la instalación.",
    'Stories': "Mis cuentos están en el PC, no en la tarjeta: un archivo de texto por cuento en assistant-server/stories, el título en la primera línea. En español, en stories/es. Sin archivos, me invento uno.",
}
