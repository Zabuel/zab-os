import re

ABOUT = 'Aplicaciones: abre el metrónomo, pon la radio.'
APPS = [('Web Radio', r'web ?radio|radio', 'la radio'),
        ('Music Player', r'reproductor de m[uú]sica|reproductor|m[uú]sica', 'el reproductor de música'),
        ('Voice Memo', r'grabadora(?: de voz)?|notas de voz', 'la grabadora'), ('Sound Meter', r'son[oó]metro', 'el sonómetro'),
        ('Morse', r'(?:c[oó]digo )?morse', 'el morse'), ('Sound Box', r'caja de sonidos', 'la caja de sonidos'),
        ('Guitar Tuner', r'afinador(?: de guitarra)?', 'el afinador'), ('Metronome', r'metr[oó]nomo', 'el metrónomo'),
        ('Relax', r'relajaci[oó]n', 'la relajación'), ('Car Travel', r'viaje en coche|coche', 'el viaje en coche'),
        ('Keyboard', r'teclado', 'el teclado'), ('Air Mouse', r'rat[oó]n(?: a[eé]reo)?', 'el ratón'),
        ('ShortCut', r'atajos', 'los atajos'), ('Gamepad', r'mando de juegos|gamepad', 'el mando de juegos'),
        ('Spirit Level', r'nivel(?: de burbuja)?', 'el nivel'), ('Vault', r'cofre|caja fuerte|contraseñas', 'el cofre'), ('TaskList', r'task ?list|listas? de tareas', 'las listas'), ('Torch', r'linterna', 'la linterna'), ('TV Remote', r'mando(?: a distancia| de la tele)?', 'el mando de la tele'),
        ('QR Code', r'(?:c[oó]digo )?qr', 'el código QR'), ('Notepad', r'bloc de notas|notas', 'el bloc de notas'),
        ('Calculator', r'calculadora', 'la calculadora'), ('Converter', r'conversor', 'el conversor'),
        ('Dice', r'dados?', 'los dados'), ('Alarm', r'alarma|despertador', 'la alarma'),
        ('Countdown', r'temporizador|cuenta atr[aá]s', 'el temporizador'), ('Stopwatch', r'cron[oó]metro', 'el cronómetro'),
        ('Pomodoro', r'pomodoro', 'el pomodoro'), ('World Clock', r'reloj mundial', 'el reloj mundial'),
        ('Days Left', r'd[ií]as restantes|cuenta de d[ií]as', 'la cuenta de días'), ('Calendar', r'calendario|agenda', 'el calendario'),
        ('Wi-Fi Setup', r'(?:ajustes|configuraci[oó]n) (?:del |de )?wi-?fi', 'los ajustes del wifi'),
        ('Wi-Fi Transfer', r'transferencia(?: de archivos)?(?: wi-?fi)?', 'la transferencia'), ('USB Drive', r'memoria usb', 'la memoria USB'),
        ('Charge', r'(?:modo (?:de )?)?carga', 'el modo de carga'), ('PassBomb', r'pasa ?la ?bomba|bomba', 'PassBomb'),
        ('Marble Maze', r'laberinto', 'el laberinto'), ('Tightrope', r'equilibrista', 'el equilibrista'),
        ('Brick Breaker', r'rompe ?ladrillos', 'el rompeladrillos'), ('Echo', r'(?:juego )?eco|simon', 'el juego Eco'),
        ('Vocalize', r'vocalizaci[oó]n|juego de canto', 'Vocalize'), ('Reflex Duel', r'duelo de reflejos|reflejos', 'el duelo de reflejos'),
        ('Word Rain', r'lluvia de palabras', 'la lluvia de palabras'), ('Moo Box', r'caja de mu', 'la caja de mu'),
        ('Minesweeper', r'buscaminas', 'el Buscaminas'), ('Hangman', r'ahorcado', 'el Ahorcado'), ('Mystery Word', r'palabra oculta|wordle', 'la palabra oculta'), ('Numbers & Letters', r'cifras y letras', 'Cifras y letras'),
        ('Fireworks', r'fuegos artificiales', 'los fuegos artificiales'), ('News', r'noticias|fuentes rss|rss', 'las noticias'),
        ('Weather', r'(?:el )?tiempo|meteorolog[ií]a', 'el tiempo'),
        ('GPS', r'gps', 'el GPS'),
        ('Speedometer', r'veloc[ií]metro', 'el velocímetro'),
        ('GPS Track', r'rutas?(?: gps)?', 'las rutas'),
        ('Find Back', r'volver(?: al coche)?', 'Volver'),
        ('Geocaching', r'geocaching', 'el geocaching'),
        ('Zone Alert', r'alerta de zona', 'la alerta de zona'),
        ('Sun Clock', r'sol|amanecer', 'el reloj solar'),
        ('Radio Analyzer', r'analizador(?: de)?(?: radio)?', 'el analizador de radio'),
        ('MeshChat', r'mesh ?chat|メッシュチャット', 'MeshChat'),
        ('BLE Scanner', r'esc[aá]ner (?:ble|bluetooth)|buscador de localizadores|buscar (?:un )?localizador(?:es)?|buscar (?:un )?tracker|lectura de aparato|leer (?:un )?aparato(?: ble| bluetooth)?', 'el escáner BLE'),
        ('BLE Radar', r'radar (?:ble|bluetooth)', 'el radar BLE')]
STRICT = {'Dice', 'Pomodoro'}
START = (r"^\W*(?:(?:vale|oye|pixel|por favor|puedes|podr[ií]as)\W+)*(?P<verb>abre|abrir|lanza|inicia|arranca|mu[eé]stra(?:me)?|"
         r"ense[ñn]a(?:me)?|enciende|pon(?:me)?|poner|ve a)\s+(?P<app>(?:la )?(?:app|aplicaci[oó]n) (?:de |del )?)?"
         r"(?:(?:el|la|los|las|un|una|mi|mis) )?")
END = r"(?:\W+por favor)?\W*$"


def command(text, said):
    found = re.search(f'{START}(?:{said}){END}', text)
    if found:
        verb = found['verb']
        return verb.startswith(('abr', 'mu', 'ens')), verb.startswith(('pon', 'enc')), bool(found['app'])


def opening(answer):
    return f'Abro {answer}.'
