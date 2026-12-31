"""La chaîne du serveur avec de faux modèles (ni Whisper, ni Piper, ni Ollama) : python tests/serveur.py"""
import sys
import threading
import time
import urllib.request
from http.server import ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import harness as h  # noqa: E402  (ne touche pas à state.json)

import lang  # noqa: E402
import server  # noqa: E402

ASKED = []


def fake_chat(messages, usable, length=0):
    ASKED.append(messages)
    return {'role': 'assistant', 'content': '[joie] Réponse du modèle.'}


server.chat = fake_chat


# Une question, le début d'une aventure et son arrêt, dans chaque langue
TALKS = {'fr': ('Pourquoi le ciel est bleu ?', 'Raconte-moi une aventure de pirates', 'stop'),
         'en': ('Why is the sky blue?', 'Tell me an adventure with pirates', 'stop'),
         'es': ('¿Por qué el cielo es azul?', 'Cuéntame una aventura de piratas', 'stop'),
         'de': ('Warum ist der Himmel blau?', 'Erzähl mir ein Abenteuer mit Piraten', 'stopp'),
         'ja': ('空はどうして青いの？', '海賊の冒険を始めて', 'やめて')}


def assistant():
    fake = server.Assistant.__new__(server.Assistant)
    fake.history, fake.voices, fake.lock = [], {}, threading.Lock()
    fake.speak = lambda text: b'son'
    fake.foreign = lambda text, path: b'son'
    return fake


def web(check):
    """De vraies requêtes HTTP : la langue vient de l'en-tête X-Lang, à chaque fois."""
    started = []

    class Server(ThreadingHTTPServer):
        def __init__(self, address, handler):
            super().__init__(('127.0.0.1', 0), handler)  # un port libre : le serveur de l'utilisateur peut tourner
            started.append(self)

    server.ThreadingHTTPServer, server.discovery, server.token = Server, lambda *a: None, lambda: 'essai'
    server.voice_path = lambda code: Path(__file__)  # comme si toutes les voix étaient là
    fake = assistant()
    said = {'fr': 'Minuteur 5 minutes', 'en': 'Set a timer for 5 minutes', 'es': 'Temporizador de 5 minutos',
            'de': 'Timer auf 5 Minuten', 'ja': '5分のタイマー'}
    fake.listen = lambda pcm, hint=None: said[lang.code()]
    fake.speak = lambda text: f'{lang.code()}:{text}'.encode()
    fake.last = None
    threading.Thread(target=server.serve, args=(fake, '127.0.0.1'), daemon=True).start()
    while not started:
        time.sleep(0.05)

    def post(path, body, asked):
        headers = {'X-Sign': server.sign(b'essai', body)} | ({'X-Lang': asked} if asked else {})
        address = f'http://127.0.0.1:{started[0].server_port}{path}'
        with urllib.request.urlopen(urllib.request.Request(address, body, headers), timeout=10) as answer:
            return answer.status, answer.headers, answer.read()

    for asked, code in (('en', 'en'), (None, 'fr'), ('ja', 'ja'), ('it', 'fr'), ('es', 'es'), ('de', 'de'), ('en', 'en')):
        _, headers, sound = post('/ask', bytes(3200), asked)
        check(f'/ask X-Lang={asked} : {sound.decode()!r}',
              sound.decode().startswith(f'{code}:') and headers['X-Set-Timer'].startswith('300;'))
        _, _, sound = post('/say', b'sync address x', asked)
        check(f'/say X-Lang={asked}', sound.decode().startswith(f'{code}:'))
        _, _, answer = post('/say', b'options', asked)
        check(f'/say options X-Lang={asked}', answer.startswith(b'voix='))
    started[0].shutdown()


def main():
    failures = 0

    def check(name, good):
        nonlocal failures
        failures += not good
        print('ok  ' if good else 'RATE', name)

    for code in lang.available():
        h.reset()
        lang.use(code)
        pixel = assistant()
        pixel.language = code
        state = h.state()
        ASKED.clear()
        for question in TALKS[code]:
            said = pixel.think(question, state)
            check(f'{code} {question!r} -> {said[0]!r}', bool(said[0]))
        check(f'{code} consigne du modèle', ASKED[0][0]['content'].startswith(server.words().PROMPT.split('{')[0]))
        pixel.switch(code)
        check(f'{code} conversation gardée dans la même langue', bool(pixel.history))
    lang.use('es')
    heard = server.Assistant.__new__(server.Assistant)
    heard.ear = type('Ear', (), {'transcribe': lambda *a, **k: ([type('S', (), {'text': ' Píxel, abre el metrónomo.'})], None)})()
    said = heard.listen(bytes(320))
    check(f'es « Píxel » -> {said!r}', server.after_wake(said) == 'abre el metrónomo.')
    from skills import caractere, voix
    lang.use('fr')
    h.reset()
    pixel = assistant()
    state = h.state()
    for question in ('Sois grognon', 'Raconte une aventure de pirates', 'stop', "C'est quoi un majordome ?"):
        pixel.think(question, state)
    check('grognon gardé après des phrases ordinaires', caractere.current() == 'grognon')
    check('grognon dans la consigne', 'grognon et râleur' in ASKED[-1][0]['content'])
    check('voix du caractère', voix.current() == (caractere.CHARACTERS['grognon'], ''))
    check('écran Options', voix.options('options caractere=pirate') == 'voix=normale;vitesse=3;caractere=pirate')
    pixel.think('Pourquoi le ciel est bleu ?', state)
    check('conversation effacée au changement', len(ASKED[-1]) == 2)
    pixel.think('Comment dit-on merci en japonais ?', state)
    check('traduction sans caractère', 'joyeux et curieux' in ASKED[-1][0]['content'] and 'pirate' not in ASKED[-1][0]['content'])
    voix.options('options voix=robot')
    check('la voix choisie reste', voix.current() == voix.VOICES['robot'])
    pixel.think('Redeviens normal', state)
    check('retour au normal', caractere.current() == 'normal')
    h.reset()
    web(check)
    print(failures, 'échec(s)')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
