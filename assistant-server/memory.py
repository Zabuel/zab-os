"""Ce que l'assistant garde d'une fois sur l'autre (voix choisie, rappels) : state.json."""
import json
from pathlib import Path

PATH = Path(__file__).resolve().parent / 'state.json'


def read():
    try:
        return json.loads(PATH.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return {}


def load(key, default):
    return read().get(key, default)


def save(key, value):
    state = read() | {key: value}
    PATH.write_text(json.dumps(state, ensure_ascii=False, indent=1), encoding='utf-8')
