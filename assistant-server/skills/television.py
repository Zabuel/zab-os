"""Programme de la télévision française (TNT), lu dans le guide XMLTV public de xmltvfr.fr.
Le fichier (environ 1,3 Mo) est gardé dans cache_tv.zip et repris une fois par jour."""
import io
import re
import time
import unicodedata
import urllib.request
import xml.etree.ElementTree as XML
import zipfile
from datetime import datetime, timedelta
from pathlib import Path

import tools

from . import Result

PRIORITY = 3  # avant le calendrier, qui prendrait « ce soir » pour lui
ABOUT = "Programme télé : qu'y a-t-il à la télé ce soir ?"
URL = 'https://xmltvfr.fr/xmltv/xmltv_tnt.zip'
CACHE = Path(__file__).resolve().parent.parent / 'cache_tv.zip'
MAIN = ['tf1', 'france2', 'france3', 'canalplus', 'france5', 'm6', 'arte']  # « à la télé », sans chaîne
ASKS = re.compile(r"\bprogrammes? (?:de )?(?:la )?(?:tv|télé\w*)\b|\bà la (?:télé\w*|tv)\b|\bprogramme de ce soir\b|\bquoi la (?:télé\w*|tv)\b", re.I)  # « à la » est parfois avalé
# « il y a quoi sur TF1 ce soir ? » : une chaîne et un moment suffisent
ON = re.compile(r"\b(?:sur|de) (.+)", re.I)
WHEN = re.compile(r"\bce soir\b|\bdemain soir\b|\bmaintenant\b|\ben ce moment\b|\btout de suite\b", re.I)
# Une note, un rappel ou un rendez-vous qui parle de télé n'est pas pour nous
OTHERS = re.compile(r"\b(note|retiens|souviens|rappelle|ajoute|planning|calendrier|agenda|rendez[- ]vous)\b", re.I)
NOW = re.compile(r"\bmaintenant\b|\ben ce moment\b|\btout de suite\b|\blà\b|\bactuellement\b", re.I)
# Ce que la transcription fait de « TF1 »
HEARD = re.compile(r"\b(?:t[eé]u?f+ ?(?:1\b|un\b|in\b|ain\b)|teufin|teffin|tes fins\b)", re.I)
NUMBERS = {'un': '1', 'une': '1', 'deux': '2', 'trois': '3', 'quatre': '4', 'cinq': '5', 'six': '6'}

loaded = (None, None)  # (date du fichier lu, {clé: (nom, [(début, fin, titre)])})


def key(name):
    """« France Deux », « france 2 » → france2 ; « Canal+ » → canalplus."""
    text = unicodedata.normalize('NFD', name.lower().replace('+', ' plus '))
    words = re.findall(r'[a-z0-9]+', ''.join(c for c in text if not unicodedata.combining(c)))
    for i in range(1, len(words)):
        if words[i - 1] in ('tf', 'france', 'm', 'w'):
            words[i] = NUMBERS.get(words[i], words[i])
    return ''.join(words)


def read(data):
    """Le guide XMLTV compressé, rangé par chaîne."""
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        root = XML.fromstring(archive.read(archive.namelist()[0]))
    ids, guide = {}, {}
    for channel in root.iter('channel'):
        name = channel.findtext('display-name') or channel.get('id')
        ids[channel.get('id')] = key(name)
        guide[key(name)] = (name, [])
    for item in root.iter('programme'):
        title = item.findtext('title')
        if item.get('channel') in ids and title and item.get('stop'):
            start, stop = (datetime.strptime(item.get(a), '%Y%m%d%H%M%S %z').astimezone() for a in ('start', 'stop'))
            guide[ids[item.get('channel')]][1].append((start, stop, title))
    for _, shows in guide.values():
        shows.sort(key=lambda show: show[0])
    return guide


def download():
    print('consultation : programme télé (xmltvfr.fr)', flush=True)
    request = urllib.request.Request(URL, headers=tools.AGENT)
    with urllib.request.urlopen(request, timeout=20, context=tools.SECURE) as answer:
        data = answer.read(30_000_000)
    read(data)  # un fichier abîmé ne remplace pas le précédent
    CACHE.write_bytes(data)


def guide():
    """Le guide du jour ; à défaut le précédent ; None sans rien."""
    global loaded
    if not CACHE.exists() or time.time() - CACHE.stat().st_mtime > 12 * 3600:
        try:
            download()
        except Exception as error:
            print(f'programme télé : {type(error).__name__} {error}', flush=True)
    if not CACHE.exists():
        return None
    stamp = CACHE.stat().st_mtime
    if loaded[0] != stamp:
        loaded = (stamp, read(CACHE.read_bytes()))
    return loaded[1]


def channel_in(text, channels):
    """La chaîne nommée dans la phrase : le nom le plus long l'emporte (TF1 Séries Films avant TF1)."""
    words = text.split()
    found = []
    for i in range(len(words)):
        for j in range(i + 1, min(i + 5, len(words) + 1)):
            candidate = key(' '.join(words[i:j]))
            if candidate in channels:
                found.append(candidate)
    return max(found, key=len) if found else None


def hour(moment):
    return f'{moment.hour} heures' + (f' {moment.minute:02d}' if moment.minute else '')


def evening(shows, day):
    """Les émissions de la soirée : la première partie (après 20 h 45) puis les suivantes."""
    begin = datetime(day.year, day.month, day.day, 20, 45).astimezone()
    last = begin + timedelta(hours=3, minutes=15)
    return [s for s in shows if begin <= s[0] <= last and s[1] - s[0] >= timedelta(minutes=20)] \
        or [s for s in shows if s[0] <= begin < s[1]]


def answer_for(question, channels, now=None):
    now = now or datetime.now().astimezone()
    name = channel_in(question, channels)
    wanted = [name] if name else [c for c in MAIN if c in channels]
    tomorrow = bool(re.search(r'\bdemain\b', question, re.I))
    live = bool(NOW.search(question))
    moment = 'En ce moment' if live else 'Demain soir' if tomorrow else 'Ce soir'
    day = now.date() + timedelta(days=1 if tomorrow else 0)
    lines = []
    for channel in wanted:
        title, shows = channels[channel]
        chosen = [s for s in shows if s[0] <= now < s[1]] if live else evening(shows, day)
        if not chosen:
            continue
        start, _, show = chosen[0]
        if name:
            after = [s for s in shows if s[0] >= chosen[0][1] and s[1] - s[0] >= timedelta(minutes=20)][:1]
            then = f' Ensuite, à {hour(after[0][0])} : {after[0][2]}.' if after else ''
            since = f'depuis {hour(start)}' if live else f'à {hour(start)}'
            return Result(f'{moment} sur {title}, {since} : {show}.{then}', 'joie')
        lines.append(f'sur {title}, {show}')
    if not lines:
        return Result("Je n'ai pas le programme pour ce moment-là.", 'triste')
    return Result(f"{moment} : " + ' ; '.join(lines) + '.', 'joie', length=450)


def handle(question, state):
    text = HEARD.sub('TF1', question.replace('’', "'"))
    if OTHERS.search(text):
        return None
    asks = ASKS.search(text)
    on = ON.search(text)
    # Sans « télé », il faut « sur <chaîne> » et un moment, pour ne pas voler d'autres questions
    if not asks and not (on and WHEN.search(text)):
        return None
    if not tools.WEB:
        return Result("La consultation d'internet est désactivée, je ne peux pas lire le programme.", 'triste') if asks else None
    channels = guide()
    if channels is None:
        return Result("Je n'arrive pas à récupérer le programme télé.", 'triste') if asks else None
    if not asks and not channel_in(on[1], channels):
        return None
    if asks and re.search(r'\bsur\b', text, re.I) and not channel_in(text, channels):
        return Result("Je ne connais pas cette chaîne : je n'ai que celles de la TNT.", 'pensif')
    return answer_for(text, channels)
