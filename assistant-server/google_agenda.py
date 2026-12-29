"""Lecture de Google Agenda par son « adresse secrète au format iCal » (lecture seule).

L'adresse donne accès à tout l'agenda : elle est saisie dans une fenêtre du PC (google_window.py),
gardée chiffrée dans google_key.txt (ignoré par git) et jamais affichée. Le chiffrement est celui de
Windows (DPAPI) : seul ce compte Windows, sur ce PC, peut la relire."""
import base64
import ctypes
import os
import subprocess
import sys
import threading
import time
import unicodedata
import urllib.error
import urllib.request
from datetime import date, datetime, timedelta
from pathlib import Path

import tools

KEY = Path(__file__).with_name('google_key.txt')
SETTINGS = 'https://calendar.google.com/calendar/u/0/r/settings'
PREFIX = 'https://calendar.google.com/calendar/ical/'
MARK = 'chiffre:'
MOST = 250          # le Cardputer garde de la place pour la saisie
WAIT = 110          # secondes laissées pour coller l'adresse
NAME_BYTES = 60

job = {'state': 'idle'}
lock = threading.Lock()


def dpapi(data, protect):
    """Chiffre ou déchiffre avec la clé du compte Windows."""
    class Blob(ctypes.Structure):
        _fields_ = [('size', ctypes.c_uint32), ('data', ctypes.POINTER(ctypes.c_ubyte))]

    source = Blob(len(data), (ctypes.c_ubyte * len(data)).from_buffer_copy(data))
    result = Blob()
    crypt = ctypes.windll.crypt32
    call = crypt.CryptProtectData if protect else crypt.CryptUnprotectData
    if not call(ctypes.byref(source), None, None, None, None, 1, ctypes.byref(result)):  # 1 : sans fenêtre
        raise OSError('chiffrement Windows refusé')
    try:
        return ctypes.string_at(result.data, result.size)
    finally:
        ctypes.windll.kernel32.LocalFree(result.data)


def valid(line):
    return line.startswith(PREFIX) and line.endswith('.ics') and not any(c.isspace() for c in line)


def save_addresses(lines, key=None):
    secret = dpapi('\n'.join(lines).encode('utf-8'), True)
    (key or KEY).write_text(MARK + base64.b64encode(secret).decode('ascii') + '\n', encoding='ascii')


def addresses():
    if not KEY.exists():
        return []
    text = KEY.read_text(encoding='utf-8-sig', errors='replace').strip()
    if text.startswith(MARK):
        try:
            text = dpapi(base64.b64decode(text[len(MARK):]), False).decode('utf-8')
        except (OSError, ValueError):  # venu d'un autre PC ou abîmé : à ressaisir
            print('agenda Google : adresse enregistrée illisible, à ressaisir', flush=True)
            return []
        return [line for line in text.splitlines() if valid(line)]
    found = [line.strip() for line in text.splitlines() if valid(line.strip())]
    if found:  # collée en clair dans le fichier : on la chiffre aussitôt
        save_addresses(found)
    return found


window = None


def ask_for_address():
    """Ouvre sur le PC la fenêtre où coller l'adresse, une seule à la fois."""
    global window
    if window and window.poll() is None:
        return
    quiet = Path(sys.executable).with_name('pythonw.exe')  # sans console
    program = str(quiet) if quiet.exists() else sys.executable
    window = subprocess.Popen([program, str(Path(__file__).with_name('google_window.py')), str(KEY)])


def clean(name):
    """Un titre que le Cardputer sait afficher : sans « ; », sans emoji, assez court."""
    name = unicodedata.normalize('NFC', str(name)).replace('’', "'").replace(';', ',')
    name = ''.join(' ' if c.isspace() else c for c in name if c.isspace() or ' ' <= c <= 'ſ')
    name = ' '.join(name.split()) or 'Rendez-vous'
    return name.encode('utf-8')[:NAME_BYTES].decode('utf-8', 'ignore').strip()


def convert(data, today):
    """Les évènements du texte iCal pour les 12 mois qui viennent : (date, heure, nom)."""
    import icalendar              # importés ici : sans eux le reste du serveur marche
    import recurring_ical_events
    calendar = icalendar.Calendar.from_ical(data)
    last = today + timedelta(days=365)
    found = set()
    for event in recurring_ical_events.of(calendar, skip_bad_series=True).between(today, last + timedelta(days=1)):
        if str(event.get('STATUS', '')).upper() == 'CANCELLED' or 'DTSTART' not in event:
            continue
        start = event['DTSTART'].dt
        name = clean(event.get('SUMMARY', ''))
        if isinstance(start, datetime):
            local = start.astimezone() if start.tzinfo else start
            if today <= local.date() <= last:
                found.add((local.date().isoformat(), local.strftime('%H:%M'), name))
            continue
        # Journée(s) entière(s) : une ligne par jour, la fin n'est pas comprise
        end = event['DTEND'].dt if 'DTEND' in event else start + timedelta(days=1)
        day = max(start, today)
        while day < max(end, start + timedelta(days=1)) and day <= last:
            found.add((day.isoformat(), '', name))
            day += timedelta(days=1)
    return sorted(found)


def download(url):
    request = urllib.request.Request(url, headers=tools.AGENT)
    with urllib.request.urlopen(request, timeout=30, context=tools.SECURE) as answer:
        data = answer.read(20_000_000)
    if b'END:VCALENDAR' not in data[-200:]:
        raise ValueError('agenda incomplet')
    return data


def run():
    opened, limit = False, time.time() + WAIT
    while not addresses():
        if not opened:
            job.update(state='address')
            ask_for_address()
            opened = True
        if time.time() > limit:
            return job.update(state='error', error='address')
        time.sleep(1)
    job.update(state='wait')
    try:
        events = sorted(set().union(*(convert(download(url), date.today()) for url in addresses())))
    except ImportError:
        return job.update(state='error', error='library')
    except urllib.error.HTTPError as error:
        print(f'agenda Google : erreur {error.code}', flush=True)
        if error.code in (401, 403, 404, 410):  # adresse périmée : la fenêtre reviendra
            KEY.unlink(missing_ok=True)
        return job.update(state='error', error='refused')
    except Exception as error:  # jamais le message : il peut contenir l'adresse
        print(f'agenda Google : {type(error).__name__}', flush=True)
        return job.update(state='error', error='internet')
    print(f'agenda Google : {len(events)} évènements sur 12 mois', flush=True)
    job.update(state='ok', omitted=max(0, len(events) - MOST),
               events=[{'date': d, 'time': t, 'name': n} for d, t, n in events[:MOST]])


def request(what):
    """« start » lance la lecture, « poll » demande où elle en est. Ne bloque jamais."""
    global job
    with lock:
        if what == 'start' and job['state'] not in ('wait', 'address'):
            job = {'state': 'wait'}
            threading.Thread(target=run, daemon=True).start()
        answer = dict(job)
    if answer['state'] == 'ok':  # le Cardputer lit ces champs dans cet ordre
        answer = {'state': 'ok', 'count': len(answer['events']), 'omitted': answer['omitted'], 'events': answer['events']}
    return answer
