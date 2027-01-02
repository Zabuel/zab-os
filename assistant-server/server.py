"""Assistant vocal local : Whisper (écoute), Ollama (réflexion), Piper (voix).

  .venv\\Scripts\\python.exe server.py            serveur pour le Cardputer
  .venv\\Scripts\\python.exe server.py --test     essai sans Cardputer, écrit des WAV dans essais\\

Le code secret (token.txt, copié sur la carte du Cardputer) ne circule jamais sur le réseau :
il sert à signer (HMAC-SHA256).
UDP  : « ZABAI? <aléa> » diffusé ; réponse « ZABAI! <signature de l'aléa> ».
POST /ask : corps = son PCM 16 bits mono 16 kHz, en-tête X-Sign = signature du corps.
Avec l'en-tête X-Wake, la phrase n'est traitée que si elle commence par « Pixel » (sinon 204).
« Pixel » seul répond « Oui ? » avec l'en-tête X-Follow : la phrase suivante est la question.
X-City : la ville de l'appli Météo.
X-Lang : la langue du Cardputer (fr, en...) ; sans lui, ou si elle n'est pas prête, le français.
X-Do : appli à ouvrir, volume, luminosité ou note à écrire.
En-tête X-Timer de la demande : secondes restantes au minuteur du Cardputer. En réponse,
X-Set-Timer « total;rappels » lui ordonne d'en lancer un (« 0; » : annuler).
X-Calendar : les évènements à venir du calendrier du Cardputer.
POST /say : corps signé « total:restant » (minuteur), « tard », « notes » suivi de la note ou « due » (ce qu'il a à dire de
lui-même : rappels, pomodoro ; 204 s'il n'a rien). Réponse = la voix.
X-Courses : la liste de courses du Cardputer, renvoyée quand elle change.
Longues réponses : avec X-Stream: 1, /ask (ou /say « notes ») ne renvoie que les premières phrases et X-More: <id> ;
la suite se demande par /say « next <id> 1 », puis 2… tant que X-More revient. Sans X-Stream, tout d'un coup.
/say « again » redonne le dernier son de /ask ou /say, quand la carte l'a mal écrit.
/say « options », « options voix=robot », « options vitesse=4 » (1 à 5), « options caractere=pirate » : réponse texte
« voix=…;vitesse=…;caractere=… » ;
« options test » : la voix d'un exemple.
POST /calendar : « start » puis « poll », lecture de Google Agenda (JSON).
Réponse   : WAV de la voix ; en-têtes X-Heard, X-Reply (UTF-8 encodé URL) et X-Emotion.
"""
import hmac
import importlib
import io
import json
import os
import re
import secrets
import socket
import subprocess
import difflib
import sys
import sysconfig
import threading
import time
import unicodedata
import urllib.parse
import urllib.request
import wave
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent

# Les bibliothèques NVIDIA installées par pip ne sont pas trouvées toutes seules sous Windows.
for name in ('cublas', 'cudnn'):
    folder = Path(sysconfig.get_paths()['purelib']) / 'nvidia' / name / 'bin'
    if folder.is_dir():
        os.environ['PATH'] = f'{folder}{os.pathsep}{os.environ["PATH"]}'
        os.add_dll_directory(str(folder))

import numpy as np
from faster_whisper import WhisperModel
from piper import PiperVoice, SynthesisConfig

import google_agenda
import lang
import settings
import skills
import tools

CONFIG = settings.load()
if CONFIG['device'] not in ('cuda', 'cpu'):  # « auto »
    import ctranslate2
    CONFIG['device'] = 'cuda' if ctranslate2.get_cuda_device_count() else 'cpu'
tools.WEB = CONFIG['web']

PORT = 8737
RATE = 16000
MAX_BYTES = RATE * 2 * 30  # 30 secondes de question
OLLAMA = 'http://127.0.0.1:11434/api/chat'
MODEL = CONFIG['model']
PITCH = CONFIG['pitch']  # hauteur de la voix : 1 = voix d'origine


def chat(messages, usable, length=250):
    body = {'model': MODEL, 'messages': messages, 'tools': usable, 'stream': False, 'think': False,
            'keep_alive': '30m', 'options': {'temperature': 0.6, 'num_predict': length, 'num_ctx': 8192}}
    request = urllib.request.Request(OLLAMA, json.dumps(body).encode(), {'Content-Type': 'application/json'})
    with urllib.request.urlopen(request, timeout=180) as answer:
        return json.load(answer)['message']


def words():
    """Les textes de la langue de la demande en cours (lang/<code>/server.py)."""
    return lang.of('server')


def prompt(length, plain=False):
    """La consigne du modèle, avec le caractère choisi ; « plain » pour les traductions."""
    mood, style = words_of_character()['normal'] if plain else skills.caractere.trait()
    return words().PROMPT.format(length=length, mood=mood, style=style)


def words_of_character():
    return lang.of('caractere').TRAITS


def voice_path(code):
    """Le modèle de la voix d'une langue ; celle de config.json pour le français."""
    lang_voice = importlib.import_module(f'lang.{code}.server').VOICE
    return ROOT / 'models' / 'piper' / f"{lang_voice or CONFIG['voice']}.onnx"


def pick_language(asked):
    """La langue demandée si elle est prête (textes et voix installés), le français sinon."""
    ready = asked in lang.available() and voice_path(asked).exists()
    return asked if ready and (asked != 'ja' or skills.interprete.reads_japanese()) else 'fr'


def spoken(text):
    """Sépare l'émotion et retire ce que la voix ne sait pas dire."""
    text = text.split('<channel|>')[-1]  # le modèle laisse parfois passer sa réflexion avant ce repère
    tag = re.search(r'\[(\w+)\]', text)
    emotion = words().EMOTIONS.get(tag.group(1).lower(), 'neutre') if tag else 'neutre'
    text = re.sub(r'\[[^\]]*\]|https?://\S+|[*_#`]|[\U0001F000-\U0001FAFF\u2600-\u27BF\uFE0F]', '', text)
    return ' '.join(text.split()) or words().NO_ANSWER, emotion


def plain(word):
    return ''.join(c for c in unicodedata.normalize('NFD', word.lower()) if c.isalnum() and not unicodedata.combining(c))


def like(word, wanted, least):
    return difflib.SequenceMatcher(None, word, wanted).ratio() >= least


def after_wake(heard):
    """Ce qui suit « Pixel », ou None si la phrase ne commence pas ainsi."""
    own = getattr(words(), 'after_wake', None)
    if own:
        return own(heard)
    said = re.findall(r"[^\s,.!?;:«»\"]+", heard)
    keys = [plain(w) for w in said]
    used = 0
    for name in words().WAKE:
        if keys and (like(keys[0], name, 0.8) or like(keys[0], 'hey' + name, 0.75)):
            used = 1
        elif len(keys) > 1 and keys[0] in words().GREETINGS:
            if like(keys[1], name, 0.7):
                used = 2
            elif len(keys) > 2 and like(keys[1] + keys[2], name, 0.75):
                used = 3
        if used:
            break
    if not used:
        return None
    rest = heard
    for word in said[:used]:
        rest = rest.split(word, 1)[1]
    return rest.lstrip(' ,.!?;:-')


def reverb(sound, rate, seconds=0.7, wet=0.7):
    """Une réverbération : des milliers de petits reflets qui s'éteignent, sans écho distinct."""
    t = np.arange(int(rate * seconds)) / rate
    room = np.random.default_rng(7).standard_normal(len(t)) * np.exp(-t / (seconds / 4.5))
    room = np.convolve(room, np.ones(4) / 4, mode='same')  # une salle qui étouffe les aigus
    room[:int(rate * 0.012)] = 0  # le temps que le premier reflet revienne
    room /= np.sqrt(np.sum(room ** 2))
    size = len(sound) + len(room)
    tail = np.fft.irfft(np.fft.rfft(sound, size) * np.fft.rfft(room, size), size)
    tail[:len(sound)] += sound
    return tail


def effects(sound, rate, effect):
    if effect == 'robot':  # timbre métallique : porteuse grave et écho très court
        sound = sound * (0.35 + 0.65 * np.sign(np.sin(2 * np.pi * 55 * np.arange(len(sound)) / rate)))
        delay = int(rate * 0.008)
        sound[delay:] += sound[:-delay].copy() * 0.6
    elif effect == 'fantome':  # tremblement lent dans une grande salle
        t = np.arange(len(sound)) / rate
        sound = np.interp(np.arange(len(sound)) + np.sin(2 * np.pi * 5 * t) * rate * 0.002, np.arange(len(sound)), sound)
        sound = reverb(sound, rate)
    peak = np.abs(sound).max(initial=1)
    return (sound * min(1.0, 30000 / peak)).astype(np.int16)


def pack(sound, rate):
    out = io.BytesIO()
    with wave.open(out, 'wb') as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(sound.tobytes())
    return out.getvalue()


def pieces(text):
    """Une longue réponse en morceaux de quelques phrases ; le premier est court, pour parler vite."""
    if len(text) <= 160:
        return [text]
    parts = []
    for part in re.split(r'(?<=[.!?…])\s+|(?<=[。！？])|(?<=\s;)\s+', text):
        parts += re.split(r'(?<=,)\s+|(?<=、)', part) if len(part) > 220 else [part]
    if len(parts[0]) > 100:  # une longue première phrase : on commence à parler dès sa première virgule
        early = re.match(r'(.{30,100}?[,;:])\s+(.+)', parts[0], re.S)
        if early:
            parts[:1] = early.groups()
    found, current = [], ''
    for part in parts:
        current = f'{current} {part}'.strip()
        if len(current) >= (100 if found else 30):
            found.append(current)
            current = ''
    if current:
        if found and len(current) < 25:
            found[-1] += f' {current}'
        else:
            found.append(current)
    return found


class Assistant:
    stream = None  # (identifiant, morceaux, sons déjà faits, langue) de la réponse en cours
    language = 'fr'  # celle de la conversation en cours
    last = b''     # le dernier son envoyé : redemandé si la carte du Cardputer l'a mal écrit

    def start_stream(self, text):
        """Le son du premier morceau et l'identifiant pour demander la suite, vide s'il n'y en a pas."""
        parts = pieces(text)
        if len(parts) == 1:
            return self.speak(text), ''
        sound = self.speak(parts[0])
        self.stream = (secrets.token_hex(4), parts, {0: sound}, lang.code())
        return sound, self.stream[0]

    def piece(self, wanted):
        """« id n » : (son, s'il reste une suite), ou None si on ne le connaît pas."""
        asked = wanted.split()
        if not self.stream or len(asked) != 2 or asked[0] != self.stream[0] or not asked[1].isdigit():
            return None
        number, (_, parts, made, code) = int(asked[1]), self.stream
        lang.use(code)  # la suite se dit dans la même langue
        if number >= len(parts):
            return None
        if number not in made:  # le même numéro redonne le même son : on peut redemander
            made[number] = self.speak(parts[number])
        return made[number], number + 1 < len(parts)

    def __init__(self):
        self.ear = WhisperModel(str(ROOT / 'models' / 'whisper'), device=CONFIG['device'],
                                compute_type='int8_float16' if CONFIG['device'] == 'cuda' else 'int8')
        self.history = []
        self.woke = False
        self.voices = {}  # une voix par langue, et celles de l'interprète : chargées au besoin
        self.lock = threading.Lock()  # une question à la fois
        lang.use('fr')
        self.load_voice(voice_path('fr'))
        self.think('Bonjour')  # charge le modèle tout de suite : la première fois peut prendre une minute
        self.history.clear()

    def listen(self, pcm, hint=None):
        sound = np.frombuffer(pcm[:len(pcm) & ~1], dtype=np.int16).astype(np.float32) / 32768
        segments, _ = self.ear.transcribe(sound, language=words().WHISPER, vad_filter=True, hotwords=hint)
        heard = ' '.join(s.text.strip() for s in segments).strip()
        return heard.replace('Píxel', 'Pixel').replace('píxel', 'pixel')  # ainsi écrit en espagnol

    def think(self, question, state={'timer': 0}):
        self.timer, self.play, self.follow, self.sound, self.courses = '', '', False, '', ''  # ordres pour le Cardputer
        self.order, self.paced = '', ()
        if getattr(self, 'character', None) != skills.caractere.current():  # sinon le modèle imite l'ancien ton
            self.history.clear()
            self.character = skills.caractere.current()
        told = self.adventure(question, state)
        if told:
            return told
        direct = skills.handle(question, state)
        if direct:
            return self.act(question, direct)
        say = words()
        system = f"{prompt(say.SHORT)} {say.context(datetime.now(), skills.city(state))}"
        messages = [{'role': 'system', 'content': system}] + self.history[-8:]
        messages.append({'role': 'user', 'content': question})
        usable = [text for _, text in tools.available().values()] + [m.tool() for m in skills.tools().values()]
        insisted = looked = False
        for name, wanted, argument in say.ASKED:
            if name in tools.available() and wanted.search(question):
                print(f'consultation : {name} {question}', flush=True)
                found = tools.call(name, {argument: question})
                messages[-1] = {'role': 'user', 'content': say.consulted(question, found)}
                usable = []
                looked = True
                break
        for turn in range(4):  # trois consultations au plus, puis il doit répondre
            message = chat(messages, usable if turn < 3 else [])
            calls = message.get('tool_calls')
            if not calls:
                if not insisted and turn < 2 and say.PROMISE.search(message.get('content', '')):
                    insisted = True  # il annonce une vérification sans la faire
                    messages += [message, {'role': 'user', 'content': say.USE_TOOL}]
                    continue
                break
            messages.append(message)
            looked = True
            for wanted in calls:
                name, arguments = wanted['function']['name'], wanted['function']['arguments']
                print(f'consultation : {name} {arguments}', flush=True)
                if name in skills.tools():  # une skill agit et donne elle-même sa réponse
                    return self.act(question, skills.tools()[name].run(arguments, state))
                messages.append({'role': 'tool', 'tool_name': name, 'content': tools.call(name, arguments)})
        if not message.get('content', '').strip():  # muet après un outil en échec : on insiste une fois
            messages.append({'role': 'user', 'content': say.ANSWER_NOW})
            message = chat(messages, [])
        if not looked and say.GIVES_UP.search(message.get('content', '')) and 'recherche_web' in tools.available():
            print(f'consultation : recherche_web {question}', flush=True)
            found = tools.call('recherche_web', {'question': question})
            messages = [messages[0], {'role': 'user', 'content': say.searched(question, found)}]
            message = chat(messages, [])
        reply, emotion = spoken(message.get('content', ''))
        # Le petit modèle annonce parfois un minuteur sans le lancer : on le lance vraiment
        if not looked and say.TIMER_SAID.search(reply):
            direct = skills.handle(say.AS_TIMER.format(question=question), state)
            if direct:
                return self.act(question, direct)
        self.remember(question, reply, emotion)
        return reply, emotion

    def remember(self, question, reply, emotion):
        tag = next((said for said, known in words().EMOTIONS.items() if known == emotion), emotion)
        self.history += [{'role': 'user', 'content': question}, {'role': 'assistant', 'content': f'[{tag}] {reply[:600]}'}]
        del self.history[:-8]

    def adventure(self, question, state):
        """Une partie en cours passe avant les skills. Renvoie None hors partie."""
        story = skills.aventure
        if not story.start(question):
            if not story.active():
                return None
            if story.stops(question):
                story.stop()
                return lang.of(story.__name__).STOPPED, 'neutre'
            called = after_wake(question)
            if self.woke or called is not None:  # « Pixel, ouvre la radio » reste un ordre
                direct = skills.handle(called or question, state)
                if direct:
                    return self.act(question, direct)
            story.answer_with(called or question)
        message = chat(story.game['messages'], [], 350)
        text, over = story.tell(message.get('content', ''))
        reply, emotion = spoken(text)
        self.follow = not over
        return reply, emotion

    def act(self, question, result):
        self.timer, self.play, self.follow, self.sound = result.timer, result.play, result.follow, result.sound
        self.courses, self.order, self.paced = result.courses, result.order, result.paced
        reply, emotion = result.reply, result.emotion
        if result.think:  # la skill fournit la matière, le modèle rédige
            system = prompt(words().LONGER if result.length else words().SHORT, result.plain)
            message = chat([{'role': 'system', 'content': system}, {'role': 'user', 'content': result.think}], [],
                           result.length or 250)
            reply, emotion = spoken(message.get('content', ''))
            if result.tail:
                reply = f'{reply} {result.tail}'
        self.remember(question, reply, emotion)
        return reply, emotion

    def paced_sound(self, pairs):
        """Des mots placés à la seconde près, pour suivre le visage."""
        said, placed, rate = {}, [], 22050
        for at, text in pairs:
            if text not in said:
                with wave.open(io.BytesIO(self.speak(text))) as wav:
                    rate = wav.getframerate()
                    said[text] = np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
                if getattr(words(), 'TRIM', False):  # des silences autour de chaque mot décaleraient le rythme
                    loud = np.flatnonzero(np.abs(said[text]) > 600)
                    if len(loud):
                        said[text] = said[text][max(0, loud[0] - rate // 50):loud[-1] + rate // 10]
            placed.append((int(at * rate), said[text]))
        out = np.zeros(max(start + len(sound) for start, sound in placed), dtype=np.int32)
        for start, sound in placed:
            out[start:start + len(sound)] += sound
        return pack(np.clip(out, -30000, 30000).astype(np.int16), rate)

    def foreign(self, text, path):
        """La voix d'une autre langue, telle quelle."""
        if path not in self.voices:
            self.voices[path] = PiperVoice.load(str(path))
        raw = io.BytesIO()
        with wave.open(raw, 'wb') as wav:
            self.voices[path].synthesize_wav(text, wav, SynthesisConfig(length_scale=1.1))
        return raw.getvalue()

    def load_voice(self, path):
        if path not in self.voices:
            self.voices[path] = PiperVoice.load(str(path))
        return self.voices[path]

    def switch(self, code):
        """Parle désormais cette langue : la conversation et les parties en cours ne se traduisent pas."""
        lang.use(code)
        if code == self.language:
            return
        self.language = code
        self.history.clear()
        skills.aventure.stop()
        skills.interprete.stop()
        skills.jeux.keep('')

    def interpret(self, pcm, mode):
        """Une phrase en mode interprète. Renvoie None si on en sort pour une demande à Pixel."""
        say, own = words(), words().WHISPER
        sound = np.frombuffer(pcm[:len(pcm) & ~1], dtype=np.int16).astype(np.float32) / 32768
        segments, info = self.ear.transcribe(sound, language=None, vad_filter=True)
        chances = dict(info.all_language_probs or [(info.language, 1)])
        code = max((own, mode['code']), key=lambda c: chances.get(c, 0))  # l'une des deux seulement
        if code != info.language:
            segments, _ = self.ear.transcribe(sound, language=code, vad_filter=True)
        heard = ' '.join(s.text.strip() for s in segments).strip()
        mode['last'] = time.time()
        if after_wake(heard) is not None:
            skills.interprete.stop()
            return None
        if not heard:
            return '', say.NOTHING_HEARD, 'pensif', self.speak(say.NOTHING_HEARD), '', '', True
        stopped = skills.interprete.stops(heard)
        if not stopped and len(sound) < RATE * 3:  # un mot seul est mal reconnu sans la langue : on réessaie dans la nôtre
            stopped = skills.interprete.stops(self.listen(pcm, say.STOP_HINT))
        if stopped:
            skills.interprete.stop()
            return heard, say.INTERPRETER_STOPPED, 'joie', self.speak(say.INTERPRETER_STOPPED), '', '', False
        target = mode['name'] if code == own else say.OWN_NAME
        message = chat([{'role': 'system', 'content': say.interpreter(target)}, {'role': 'user', 'content': heard}], [])
        reply = ' '.join(message.get('content', '').split()).strip(' «»"') or '...'
        voice = self.foreign(reply, mode['voice']) if code == own else self.speak(reply)
        return heard, reply, 'neutre', voice, '', '', True

    def foreign(self, text, path):
        """La voix d'une autre langue, telle quelle."""
        raw = io.BytesIO()
        with wave.open(raw, 'wb') as wav:
            self.load_voice(path).synthesize_wav(text, wav, SynthesisConfig(length_scale=1.1))
        return raw.getvalue()

    def speak(self, text):
        # Voix plus aiguë : dite plus lentement, puis rejouée d'autant plus vite
        pitch, effect = skills.voice()
        pitch = pitch or words().PITCH or PITCH
        raw = io.BytesIO()
        with wave.open(raw, 'wb') as wav:
            self.load_voice(voice_path(lang.code())).synthesize_wav(text, wav, SynthesisConfig(length_scale=pitch / skills.speed()))
        raw.seek(0)
        with wave.open(raw) as wav:
            rate, sound = wav.getframerate(), np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
        high = effects(np.interp(np.arange(0, len(sound), pitch), np.arange(len(sound)), sound), rate, effect)
        return pack(high, rate)

    def ask(self, pcm, wake=False, state={'timer': 0}, stream=False):
        """Renvoie None si on attendait « Pixel » et qu'il n'y est pas."""
        with self.lock:
            self.timer, self.play, self.follow, self.sound, self.courses = '', '', False, '', ''
            self.order, self.paced, self.more = '', (), ''
            self.woke = False  # « Pixel » réellement entendu
            mode = skills.interprete.active()
            if mode and wake:  # l'écoute a repris : la conversation à traduire est finie
                skills.interprete.stop()
            elif mode:
                result = self.interpret(pcm, mode)
                if result:
                    return result
            expected = skills.hint() or ''
            heard = self.listen(pcm, f"{getattr(words(), 'HOTWORD', 'Pixel')} {expected}".strip() if wake else expected or None)
            if wake:
                said, heard = heard, after_wake(heard)
                self.woke = heard is not None
                if heard is None and skills.expects(said):  # la réponse à un jeu
                    heard = said
                if heard is None:  # affiché pour le réglage, jamais enregistré
                    print(f'ignoré ({len(pcm) / RATE / 2:.1f} s) : {said or "rien de compréhensible"}', flush=True)
                    return None
                if not heard:
                    return '', words().YES, 'joie', self.speak(words().YES), '', '', True
            if not heard:
                reply, emotion = words().NOTHING_HEARD, 'triste'
                self.follow = skills.waiting()  # la partie continue
            else:
                reply, emotion = self.think(heard, state)
            if self.sound:
                sound = Path(self.sound).read_bytes()
            elif self.paced:
                sound = self.paced_sound(self.paced)
            elif stream and not self.play.startswith('='):  # « = » : le son doit durer autant que le numéro
                sound, self.more = self.start_stream(reply)
            else:
                sound = self.speak(reply)
            return heard, reply, emotion, sound, self.timer, self.play, self.play != 'sommeil' and (self.follow or reply.rstrip(' "»').endswith('?'))


def token():
    path = ROOT / 'token.txt'
    if not path.exists():
        path.write_text(secrets.token_hex(16), encoding='ascii')
    return path.read_text(encoding='ascii').strip()


def sign(secret, data):
    return hmac.new(secret, data, 'sha256').hexdigest()


def discovery(secret, host):
    """Répond au Cardputer qui cherche le PC : plus besoin de connaître son adresse."""
    udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    udp.bind((host, PORT))
    while True:
        try:
            data, sender = udp.recvfrom(128)
            if data.startswith(b'ZABAI? ') and 7 < len(data) <= 71:
                udp.sendto(b'ZABAI! ' + sign(secret, data[7:]).encode(), sender)
                print(f'le Cardputer cherche le PC ({sender[0]})', flush=True)
        except OSError:
            time.sleep(1)


def serve(assistant, host='0.0.0.0'):
    secret = token().encode()
    threading.Thread(target=discovery, args=(secret, host), daemon=True).start()

    class Handler(BaseHTTPRequestHandler):
        timeout = 20

        def do_POST(self):
            length = self.headers.get('Content-Length', '')
            if self.path not in ('/ask', '/say', '/calendar') or not length.isdigit() or not 0 < int(length) <= MAX_BYTES:
                return self.send_error(400)
            body = self.rfile.read(int(length))
            if not hmac.compare_digest(self.headers.get('X-Sign', '').encode(), sign(secret, body).encode()):
                return self.send_error(403)
            # La langue du Cardputer, pour toute la durée de cette demande
            code = pick_language(self.headers.get('X-Lang', 'fr'))
            lang.use(code)
            try:
                if self.path == '/calendar':  # synchronisation : où en est la lecture de Google
                    what = body.decode('utf-8', 'replace')
                    if what not in ('start', 'poll'):
                        return self.send_error(400)
                    answer = json.dumps(google_agenda.request(what), ensure_ascii=False,
                                        separators=(',', ':')).encode('utf-8')
                    self.send_response(200)
                    self.send_header('Content-Type', 'application/json')
                    self.send_header('Content-Length', str(len(answer)))
                    self.end_headers()
                    return self.wfile.write(answer)
                if self.path == '/say' and body == b'again':
                    if not assistant.last:
                        return self.send_error(404)
                    print('voix redemandée : mal écrite sur la carte', flush=True)
                    self.send_response(200)
                    self.send_header('Content-Type', 'audio/wav')
                    self.send_header('Content-Length', str(len(assistant.last)))
                    self.end_headers()
                    return self.wfile.write(assistant.last)
                if self.path == '/say' and body.startswith(b'next '):  # la suite d'une réponse
                    with assistant.lock:
                        found = assistant.piece(body[5:].decode('ascii', 'replace'))
                    if not found:
                        return self.send_error(404)
                    self.send_response(200)
                    if found[1]:
                        self.send_header('X-More', assistant.stream[0])
                    self.send_header('Content-Type', 'audio/wav')
                    self.send_header('Content-Length', str(len(found[0])))
                    self.end_headers()
                    return self.wfile.write(found[0])
                if self.path == '/say':
                    wanted = body.decode('utf-8', 'replace')
                    if wanted.startswith('options') and wanted != 'options test':  # l'écran Options
                        answer = skills.voix.options(wanted).encode('ascii')
                        self.send_response(200)
                        self.send_header('Content-Type', 'text/plain')
                        self.send_header('Content-Length', str(len(answer)))
                        self.end_headers()
                        return self.wfile.write(answer)
                    said = skills.due() if wanted == 'due' else None
                    text = said.reply if said else skills.caractere.sample() or words().SAMPLE if wanted == 'options test' else skills.say(wanted)
                    if not text and wanted in ('due', 'tard'):  # rien à dire : ce n'est pas une erreur
                        self.send_response(204)
                        return self.end_headers()
                    if not text:
                        return self.send_error(400)
                    more = ''
                    with assistant.lock:
                        if self.headers.get('X-Stream') == '1' and wanted.startswith(('notes', 'article', 'headlines')):
                            sound, more = assistant.start_stream(text)
                        else:
                            sound = assistant.speak(text)
                    self.send_response(200)
                    if more:
                        self.send_header('X-More', more)
                    if said:
                        print(f'annonce : {text}', flush=True)
                        self.send_header('X-Emotion', said.emotion)
                        if said.play:
                            self.send_header('X-Play', said.play)
                        if said.follow:
                            self.send_header('X-Follow', '1')
                    self.send_header('Content-Type', 'audio/wav')
                    self.send_header('Content-Length', str(len(sound)))
                    self.end_headers()
                    assistant.last = sound
                    return self.wfile.write(sound)
                wake = self.headers.get('X-Wake') == '1'
                left = self.headers.get('X-Timer', '')
                courses = self.headers.get('X-Courses')
                courses = None if courses is None else urllib.parse.unquote(courses)
                city = urllib.parse.unquote(self.headers.get('X-City', ''))[:60]
                calendar = self.headers.get('X-Calendar')
                if calendar is not None:
                    calendar = skills.agenda.parse(urllib.parse.unquote(calendar))
                with assistant.lock:
                    assistant.switch(code)
                result = assistant.ask(body, wake, {'timer': int(left) if left.isdigit() else 0, 'courses': courses,
                                                    'city': city, 'calendar': calendar},
                                       self.headers.get('X-Stream') == '1')
                if result is None:  # rien n'est gardé ni affiché
                    self.send_response(204)
                    return self.end_headers()
                heard, reply, emotion, sound, timer, play, follow = result
            except Exception as error:
                print('erreur :', error)
                return self.send_error(500)
            print(f'entendu : {heard}\nréponse ({emotion}) : {reply}', flush=True)
            self.send_response(200)
            self.send_header('Content-Type', 'audio/wav')
            self.send_header('Content-Length', str(len(sound)))
            self.send_header('X-Heard', urllib.parse.quote(heard))
            self.send_header('X-Reply', urllib.parse.quote(reply[:300]))
            self.send_header('X-Emotion', emotion)
            if assistant.more:
                self.send_header('X-More', assistant.more)
            if timer:
                self.send_header('X-Set-Timer', timer)
            if play:
                self.send_header('X-Play', play)
            if follow:
                self.send_header('X-Follow', '1')
            if assistant.courses:
                self.send_header('X-Courses', urllib.parse.quote(assistant.courses))
            if assistant.order:
                self.send_header('X-Do', urllib.parse.quote(assistant.order))
            self.end_headers()
            # Par morceaux : le délai vaut pour chacun, pas pour les trois mégaoctets d'un long son
            assistant.last = sound
            began = time.time()
            for start in range(0, len(sound), 65536):
                self.wfile.write(sound[start:start + 65536])
            print(f'voix : {len(sound) // 1024} Ko envoyés en {time.time() - began:.1f} s' +
                  (' (suite à la demande)' if assistant.more else ''), flush=True)

    print(f'assistant prêt sur le port {PORT}')
    ThreadingHTTPServer((host, PORT), Handler).serve_forever()


def to_pcm16k(wav_bytes):
    with wave.open(io.BytesIO(wav_bytes)) as wav:
        rate, sound = wav.getframerate(), np.frombuffer(wav.readframes(wav.getnframes()), dtype=np.int16)
    positions = np.arange(0, len(sound), rate / RATE)
    return np.interp(positions, np.arange(len(sound)), sound).astype(np.int16).tobytes()


def test(assistant):
    """La question est dite par Piper puis passe par toute la chaîne."""
    lang.use('fr')
    folder = ROOT / 'essais'
    folder.mkdir(exist_ok=True)
    questions = ['Bonjour ! Comment tu vas aujourd\'hui ?', 'Pourquoi le ciel est-il bleu ?',
                 'Raconte-moi une blague sur les robots.', 'J\'ai raté mon train ce matin.']
    with wave.open(str(folder / 'dialogue.wav'), 'wb') as out:
        for i, question in enumerate(questions):
            spoken = assistant.speak(question)
            start = time.time()
            heard = assistant.listen(to_pcm16k(spoken))
            listened = time.time()
            reply, emotion = assistant.think(heard)
            thought = time.time()
            answer = assistant.speak(reply)
            end = time.time()
            print(f'\nQ : {question}\nentendu : {heard}\nR ({emotion}) : {reply}\n'
                  f'écoute {listened - start:.1f} s, réflexion {thought - listened:.1f} s, voix {end - thought:.1f} s')
            for part in (spoken, answer):
                with wave.open(io.BytesIO(part)) as wav:
                    if out.getnframes() == 0 and i == 0 and part is spoken:
                        out.setparams(wav.getparams())
                    out.writeframes(wav.readframes(wav.getnframes()))
                    out.writeframes(b'\0\0' * (wav.getframerate() // 2))


def running(port=PORT):
    with socket.socket() as probe:
        probe.settimeout(1)
        return probe.connect_ex(('127.0.0.1', port)) == 0


def ensure_ollama():
    """Après un redémarrage du PC, Ollama n'est pas toujours déjà là."""
    if running(11434):
        return
    program = Path(os.environ['LOCALAPPDATA']) / 'Programs' / 'Ollama' / 'ollama app.exe'
    if not program.exists():
        sys.exit("Ollama ne tourne pas et je ne le trouve pas : lance-le, puis recommence.")
    print("Démarrage d'Ollama...", flush=True)
    subprocess.Popen([str(program), '--hide'], creationflags=subprocess.DETACHED_PROCESS)
    for _ in range(90):
        if running(11434):
            return
        time.sleep(1)
    sys.exit("Ollama ne répond pas : lance-le à la main, puis recommence.")


if __name__ == '__main__':
    # Windows laisserait deux serveurs ecouter le meme port
    if '--test' not in sys.argv and running():
        sys.exit('Le serveur est deja lance : rien a faire.')
    ensure_ollama()
    print('Chargement des modèles, environ une minute...', flush=True)
    assistant = Assistant()
    if '--test' in sys.argv:
        test(assistant)
    else:
        serve(assistant)
