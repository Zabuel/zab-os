"""Pomodoro : 25 minutes de travail, 5 de pause, 15 toutes les quatre fois. Il râle si on traîne."""
import time

import lang

from . import Result

WORK, BREAK, LONG, NAG = 25 * 60, 5 * 60, 15 * 60, 60
phase, end, done, nags = '', 0.0, 0, 0


def work():
    global phase, end, nags
    phase, end, nags = 'work', time.time() + WORK, 0


def stop(reply=None):
    global phase
    phase = ''
    return Result(reply or lang.of(__name__).STOPPED, 'neutre')


def playing():
    return phase == 'waiting'


def expects(question):
    words = lang.of(__name__)
    return playing() and lang.word_count(question) <= 5 and bool(words.YES.search(question) or words.NO.search(question))


def handle(question, state):
    global done
    words = lang.of(__name__)
    if not words.NAMED.search(question):
        return None
    if words.STOPS.search(question):
        return stop() if phase else Result(words.NONE, 'neutre')
    if words.LEFT.search(question):
        if phase not in ('work', 'break'):
            return Result(words.IDLE, 'neutre')
        minutes = max(1, round((end - time.time()) / 60))
        return Result(words.left(minutes, phase == 'work'), 'joie')
    done = 0
    work()
    return Result(words.START, 'joie')


def answer(question, state):
    words = lang.of(__name__)
    if not playing():
        return None
    if words.NO.search(question):
        return stop()
    if words.YES.search(question):
        work()
        return Result(words.AGAIN, 'joie')


def due(state):
    global phase, end, done, nags
    words = lang.of(__name__)
    now = time.time()
    if not phase or now < end:
        return None
    if phase == 'work':
        done += 1
        rest = LONG if done % 4 == 0 else BREAK
        phase, end = 'break', now + rest
        return Result(words.rest(done, rest // 60), 'joie', play='danse')
    if phase == 'break':
        phase, end, nags = 'waiting', now + NAG, 0
        return Result(words.BREAK_OVER, 'surprise', follow=True)
    nags += 1
    end = now + NAG
    if nags > len(words.SCOLD):
        return stop(words.GIVE_UP)
    return Result(words.SCOLD[nags - 1], 'triste', play='fache', follow=True)
