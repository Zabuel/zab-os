"""Pomodoro : 25 minutes de travail, 5 de pause, 15 toutes les quatre fois. Il râle si on traîne."""
import random
import re
import time

from . import Result

ABOUT = 'Pomodoro : lance un pomodoro.'
WORK, BREAK, LONG, NAG = 25 * 60, 5 * 60, 15 * 60, 60
YES = re.compile(r"\b(oui|ouais|ok|d'accord|reprends?|c'est parti|go|allez)\b", re.I)
NO = re.compile(r"\b(non|stop|arrête|fini)\b", re.I)
SCOLD = ['Hé ! La pause est finie depuis un moment. Tu reprends ?', 'Je te vois traîner... Au travail ! Tu reprends ?',
         "Allô ? Ton travail ne va pas se faire tout seul. Tu reprends ?"]
phase, end, done, nags = '', 0.0, 0, 0


def work():
    global phase, end, nags
    phase, end, nags = 'work', time.time() + WORK, 0


def stop(reply="D'accord, pomodoro arrêté."):
    global phase
    phase = ''
    return Result(reply, 'neutre')


def playing():
    return phase == 'waiting'


def expects(question):
    return playing() and len(question.split()) <= 5 and bool(YES.search(question) or NO.search(question))


def handle(question, state):
    global done
    if not re.search(r'pomodoro', question, re.I):
        return None
    if re.search(r'\b(arrête|annule|stop|coupe|termine)', question, re.I):
        return stop() if phase else Result("Aucun pomodoro n'est lancé.", 'neutre')
    if re.search(r'\b(combien|reste|où en)\b', question, re.I):
        if phase not in ('work', 'break'):
            return Result("Aucun pomodoro n'est en cours.", 'neutre')
        minutes = max(1, round((end - time.time()) / 60))
        return Result(f"Encore {minutes} minutes de {'travail' if phase == 'work' else 'pause'}.", 'joie')
    done = 0
    work()
    return Result("C'est parti pour 25 minutes de travail. Concentre-toi !", 'joie')


def answer(question, state):
    if not playing():
        return None
    if NO.search(question):
        return stop()
    if YES.search(question):
        work()
        return Result('Très bien, 25 minutes. Au travail !', 'joie')


def due(state):
    global phase, end, done, nags
    now = time.time()
    if not phase or now < end:
        return None
    if phase == 'work':
        done += 1
        rest = LONG if done % 4 == 0 else BREAK
        phase, end = 'break', now + rest
        return Result(f'Bravo ! {done} pomodoro. Pause de {rest // 60} minutes.', 'joie', play='danse')
    if phase == 'break':
        phase, end, nags = 'waiting', now + NAG, 0
        return Result('La pause est finie. Tu reprends ?', 'surprise', follow=True)
    nags += 1
    end = now + NAG
    if nags > len(SCOLD):
        return stop('Bon, puisque tu ne réponds pas, j’arrête le pomodoro.')
    return Result(SCOLD[nags - 1], 'triste', play='fache', follow=True)
