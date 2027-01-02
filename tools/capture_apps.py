"""Fait les captures d'ecran des applications en pilotant le Cardputer par le cable.

Le Cardputer doit porter la version de capture de zab-os (le firmware ordinaire ne repond pas a ces commandes) :
  PLATFORMIO_BUILD_FLAGS=-DZAB_CAPTURE=1 python .claude/skills/zab-deploy/scripts/zab.py deploy --no-card
Au premier demarrage, taper son code PIN a la main sur le Cardputer (ou Esc pour rester en mode local) :
ce script ne redemarre plus jamais zab-os ensuite, donc ne le redemande jamais.
Avec le Python de PlatformIO :
  python tools/capture_apps.py DOSSIER [appli ...]
  python tools/capture_apps.py DOSSIER --menu       (une capture par entree du menu, icone + nom)
Ensuite, reinstaller la version ordinaire.

Une version de capture simule aussi, sans materiel ni risque : un clavier/souris/manette deja "branche"
(Keyboard, Air Mouse, Gamepad, ShortCut, Vault), une position GPS et un ciel de satellites (GPS,
Speedometer, GPS Track, Find Back, Geocaching, Zone Alert, Sun Clock), un signal radio (Radio Analyzer) et
quelques appareils Bluetooth alentour (BLE Scanner, BLE Radar) : voir les "#if ZAB_CAPTURE" du firmware.
"""
import hashlib, struct, sys, time, zlib
from pathlib import Path

import serial

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / '.claude' / 'skills' / 'zab-deploy' / 'scripts'))
sys.path.insert(0, str(ROOT / 'tools'))
sys.dont_write_bytecode = True
from zab import Link, die  # noqa: E402
from zab_menu import MENU, SKIPPED  # noqa: E402

# appli (nom du menu) -> scenarios. Un scenario est une liste de gestes : un nombre attend (secondes),
# « shot » photographie, « hold:ctrl » / « hold:space » / « hold:none » maintient ou relache une touche
# (jeux qui lisent le clavier en continu plutot qu'une touche a la fois), le reste est une touche (KEY).
# Une appli absente d'ici, ou donnee comme une simple liste de gestes plutot qu'un dictionnaire, n'a qu'un
# seul scenario : par defaut (liste vide), 2,5 s d'attente puis « shot », qui suffit a une appli montrant
# deja son contenu des l'ouverture. Les entrees ci-dessous existent parce que l'appli montre d'abord un
# ecran d'introduction (« Enter » la referme), un choix de mode de jeu, ou qu'elle merite plusieurs
# captures (plusieurs scenarios). Les ecrans d'aide sont toujours exclus : aucun scenario ne les ouvre.
# Aucune de ces applis n'affiche de donnees personnelles (voir les scenarios GPS/TaskList : positions et
# liste factices, propres a la capture, qui ne touchent jamais aux vraies donnees de la carte)
APPS = {
    'Dice': [1.5, 'enter', 2.5, 'shot'],
    'Calculator': [1.5, '7', '*', '6', 'enter', 1, 'shot'],
    'Converter': [2, '1', '0', '0', 1, 'shot'],
    'Metronome': [2, 'shot'],
    'Stopwatch': [1.5, 'enter', 3, 'shot'],
    'Minesweeper': [2, 'enter', 1, 'shot'],
    'Hangman': [2, 'shot'],
    'Brick Breaker': [2, 'enter', 1.5, 'shot'],
    'Fireworks': [4, 'shot'],
    'Relax': [2.5, 'shot'],
    'Countdown': [1.5, 'enter', 1.5, 'shot'],
    'Pomodoro': [1.5, 'enter', 1.5, 'shot'],
    # Ecran d'introduction (regles du jeu) a refermer avec Enter
    'Echo': [1.5, 'enter', 1.5, 'shot'],
    'Marble Maze': [1.5, 'enter', 1.5, 'shot'],
    'Tightrope': [1.5, 'enter', 1.5, 'shot'],
    'PassBomb': [1.5, 'enter', 1.5, 'shot'],
    'Word Rain': [1.5, 'enter', 1.5, 'shot'],
    'Numbers & Letters': [1.5, 'enter', 1.5, 'shot'],
    # Deux ecrans a refermer : les regles, puis le choix du niveau ou du camp
    'Vocalize': [1.5, 'enter', 1, 'enter', 1.5, 'shot'],
    # Un choix USB / Bluetooth avant de s'ouvrir ; en capture, "USB" ne touche jamais vraiment le port
    # (voir hidusb.cpp) et l'appli se croit deja connectee (connected() == true)
    'Keyboard': [1.5, 'enter', 1.5, 'shot'],
    'Air Mouse': [1.5, 'enter', 1.5, 'shot'],
    'Gamepad': [1.5, 'enter', 1.5, 'shot'],
    'ShortCut': [1.5, 'enter', 1.5, 'shot'],
    'Vault': [1.5, 'enter', 1.5, 'shot'],
    # Plusieurs scenarios : un par niveau (decor), plus un faux depart et une victoire, sur le premier
    # niveau. Le jeu lit le clavier en continu (Ctrl / Espace tenus) : "hold:" simule un appui qui dure.
    'Reflex Duel': {
        'Western (attente)': [1.5, 'enter', 'enter', 1.2, 'shot'],
        'The slap (attente)': [1.5, 'enter', '/', 'enter', 1.2, 'shot'],
        'Samurai (attente)': [1.5, 'enter', '/', '/', 'enter', 1.2, 'shot'],
        'Cream pie (attente)': [1.5, 'enter', '/', '/', '/', 'enter', 1.2, 'shot'],
        'The last cake (attente)': [1.5, 'enter', '/', '/', '/', '/', 'enter', 1.2, 'shot'],
        'Faux depart': [1.5, 'enter', 'enter', 0.5, 'hold:ctrl', 1.3, 'shot', 'hold:none'],
        'Victoire': [1.5, 'enter', 'enter', 5.5, 'hold:ctrl', 0.5, 'shot', 'hold:none'],
    },
    # Le jeu, puis la liste des trajets enregistres (touche L)
    'Car Travel': {
        'Route': [2.5, 'shot'],
        'Trajets enregistres': [2, 'l', 1, 'shot'],
    },
    # La liste des listes, puis le detail de la premiere (donnees factices : voir tasklist.cpp)
    'TaskList': {
        'Listes': [2, 'shot'],
        'Elements': [1.5, 'enter', 1, 'shot'],
    },
    # Spectre (vue par defaut), puis cascade/historique (Entree bascule, voir gpsapps.cpp)
    'Radio Analyzer': {
        'Spectre': [3, 'shot'],
        'Cascade': [3, 'enter', 3, 'shot'],
    },
}

# MENU et SKIPPED viennent de tools/zab_menu.py (meme arbre utilise par tools/build_menu_views.py) : une
# capture par entree, icone et nom, comme a l'ecran. Certaines applis "online(...)" (Assistant, Web Radio,
# World Clock, Weather, Wi-Fi Transfer) ou MeshChat (si son programme compagnon n'est pas installe) sont
# parfois absentes du menu reel (main.cpp, shown()) : walkMenu() verifie sa position a chaque pas
# (ZAB WHERE) et saute silencieusement toute entree manquante, sans jamais presser Entree au hasard


def png(path, pixels, width=240, height=135, top=0):
    """Ecrit un PNG a partir des octets bleu, vert, rouge (sans bibliotheque d'images). "top" > 0 ne garde
    que les lignes a partir de la, pour ne cadrer qu'une partie de l'ecran (icone et nom du menu)."""
    rows = b''
    for y in range(top, height):
        line = pixels[y * width * 3:(y + 1) * width * 3]
        rgb = bytearray(line)
        rgb[0::3], rgb[2::3] = line[2::3], line[0::3]
        rows += b'\0' + bytes(rgb)

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height - top, 8, 2, 0, 0, 0))
                     + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def send(link, text, tries=8):
    """Comme link.command(), mais reessaie (la carte peut rester occupee un instant) plutot que
    d'abandonner tout le script au premier incident."""
    for attempt in range(tries):
        try:
            link.port.write(f'ZAB {text}\n'.encode())
            answer = link.line(timeout=3)
            while answer.startswith('PONG '):
                answer = link.line(timeout=3)
            if answer and not answer.startswith('ERR'):
                return answer
        except serial.SerialException:
            pass
        link.port.reset_input_buffer()
        time.sleep(1)
    die(f'{text} : pas de reponse')


def shot(link, path, top=0):
    """Incident occasionnel du port serie (pas de reponse, ou une ligne de l'ecran part tronquee) : la
    capture est alors decalee, jamais reparable, d'ou une nouvelle demande plutot qu'une reprise. On
    n'utilise pas link.command() ici, qui abandonnerait tout le script au premier incident."""
    for attempt in range(8):
        try:
            link.port.write(b'ZAB SHOT\n')
            answer = link.line(timeout=3)
            while answer.startswith('PONG '):
                answer = link.line(timeout=3)
            if answer.startswith('SHOT '):
                size = int(answer.split()[1])
                data = bytearray()
                while len(data) < size:
                    part = link.port.read(min(4096, size - len(data)))
                    if not part:
                        break
                    data += part
                if len(data) == size:
                    png(path, bytes(data), top=top)
                    return bytes(data)
        except serial.SerialException:
            pass  # carte occupee un instant (ecriture ou lecture bloquee) : on reessaie
        link.port.reset_input_buffer()
        time.sleep(1)
    die('capture interrompue')


def reportSimilar(pixels):
    """Deux captures aux pixels quasi identiques peuvent trahir un scenario qui n'a pas atteint l'appli
    (ecran d'introduction, menu USB / Bluetooth...) : un meme ecran de depart pour deux scenarios differents."""
    seen = {}
    for name, data in pixels.items():
        digest = hashlib.sha256(data).hexdigest()
        seen.setdefault(digest, []).append(name)
    dupes = [names for names in seen.values() if len(names) > 1]
    if dupes:
        print('\nCaptures identiques (a verifier) :')
        for names in dupes:
            print(' ', ' = '.join(names))
    else:
        print('\nAucune capture identique a une autre.')


def play(link, folder, label, steps, pixels):
    """Joue un scenario (deja dans l'appli) et range ses captures dans "folder"."""
    number = 0
    for step in steps:
        if isinstance(step, (int, float)):
            time.sleep(step)
        elif step == 'shot':
            number += 1
            folder.mkdir(parents=True, exist_ok=True)
            data = shot(link, folder / ('%02d.png' % number))
            pixels[label if number == 1 else f'{label} #{number}'] = data
        elif step.startswith('hold:'):
            send(link, 'HOLD ' + step[5:])
        else:
            send(link, 'KEY ' + step)
            time.sleep(0.3)
    return number


def whereAmI(link):
    """Le dossier ouvert et l'entree choisie la, tels que le menu les montre vraiment (ZAB WHERE)."""
    answer = send(link, 'WHERE')
    return answer[len('WHERE '):] if answer.startswith('WHERE ') else ''


def walkMenu(link, entries, path, folder, pixels):
    """Parcourt une liste d'entrees du menu (onglets d'un meme niveau), une capture par entree ; descend
    dans un dossier puis revient au meme niveau, sans jamais lancer une appli (RUN). Verifie sa position
    avant chaque capture ou ouverture (ZAB WHERE) : une entree absente du menu reel (besoin du WiFi,
    MeshChat non installe...) est alors sautee sans bouger, au lieu de decaler tout le reste du parcours."""
    i, first, number = 0, True, 0
    while i < len(entries):
        name, children = entries[i] if isinstance(entries[i], tuple) else (entries[i], None)
        if not first:
            send(link, 'KEY /')  # passe a l'entree suivante du meme niveau
            time.sleep(0.3)
        first = False
        real = whereAmI(link).rsplit(' / ', 1)[-1]
        if real != name:
            print(f'(absente du menu reel, sautee : {" / ".join(path + [name])})')
            i += 1
            continue  # ne bouge pas : la position reelle sera comparee a l'entree suivante attendue
        number += 1
        label = ' / '.join(path + [name])
        folder.mkdir(parents=True, exist_ok=True)
        data = shot(link, folder / (f'{number:02d} - {name}.png'), top=34)
        pixels[label] = data
        print(label)
        if children:
            # "." (la fleche bas du clavier) ouvre un dossier mais ne fait jamais rien sur une simple
            # appli (main.cpp) : contrairement a Enter, aucun risque de la lancer en cas de souci
            send(link, 'KEY .')
            time.sleep(0.3)
            walkMenu(link, children, path + [name], folder / name, pixels)
            send(link, 'KEY del')  # revient au dossier parent, sur la meme entree ("fleche haut" : ';')
            time.sleep(0.3)
        i += 1


def main():
    if len(sys.argv) < 2:
        die('usage : capture_apps.py DOSSIER [appli ...] | capture_apps.py DOSSIER --menu')
    folder = Path(sys.argv[1])
    if sys.argv[2:3] == ['--menu']:
        link = Link()
        pixels = {}
        send(link, 'VOLUME 0')
        send(link, 'KEY esc')  # quitte l'appli en cours, si besoin
        time.sleep(0.2)
        send(link, 'KEY esc')  # revient a la racine du menu
        time.sleep(0.2)
        walkMenu(link, MENU, [], folder, pixels)
        send(link, 'KEY esc')
        send(link, 'VOLUME 40')
        link.port.close()
        reportSimilar(pixels)
        return
    apps = [a for a in (sys.argv[2:] or APPS) if a not in SKIPPED]
    link = Link()
    pixels = {}
    send(link, 'VOLUME 0')  # des captures silencieuses, quelle que soit l'heure
    for app in apps:
        scenarios = APPS.get(app, [2.5, 'shot'])
        if not isinstance(scenarios, dict):
            scenarios = {'': scenarios}
        for name, steps in scenarios.items():
            send(link, 'KEY esc')  # quitte l'appli en cours, si besoin
            time.sleep(0.2)
            send(link, 'KEY esc')  # revient a la racine du menu, quel que soit le dossier ouvert
            time.sleep(0.2)
            send(link, 'RUN ' + app)
            label = f'{app} - {name}' if name else app
            count = play(link, folder / app / name if name else folder / app, label, steps, pixels)
            print(label, ':', count, 'capture(s)')
    send(link, 'HOLD none')
    send(link, 'VOLUME 40')  # le volume par defaut, si la carte continue a servir apres les captures
    send(link, 'KEY esc')
    link.port.close()
    reportSimilar(pixels)


if __name__ == '__main__':
    main()
