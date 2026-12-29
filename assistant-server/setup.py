"""Installe et paramètre le serveur de l'assistant.

  python setup.py              questions, puis installation
  python setup.py --defaults   garde les réglages actuels sans rien demander
"""
import json
import os
import secrets
import shutil
import subprocess
import sys
from pathlib import Path

import settings

ROOT = settings.ROOT
VENV = ROOT / '.venv' / ('Scripts/python.exe' if os.name == 'nt' else 'bin/python')
ASK = '--defaults' not in sys.argv


def ask(question, default):
    if not ASK:
        return default
    shown = {True: 'o', False: 'n'}.get(default, default) if isinstance(default, bool) else default
    answer = input(f'{question} [{shown}] : ').strip()
    if not answer:
        return default
    if isinstance(default, bool):
        return answer.lower().startswith(('o', 'y'))
    return type(default)(answer.replace(',', '.') if isinstance(default, float) else answer)


def run(*command):
    subprocess.run([str(part) for part in command], check=True)


def configure():
    print('\n== Réglages (Entrée garde la valeur proposée) ==')
    config = settings.load()
    for key, question in (('model', 'Modèle Ollama'), ('device', 'Calcul : cuda (carte NVIDIA) ou cpu'),
                          ('whisper', 'Modèle de reconnaissance vocale'), ('voice', 'Voix Piper'),
                          ('pitch', 'Hauteur de la voix (1 = normale)'), ('city', 'Ville pour la météo'),
                          ('web', 'Recherche sur internet (o/n)')):
        config[key] = ask(question, config[key])
    settings.FILE.write_text(json.dumps(config, indent=2, ensure_ascii=False), encoding='utf-8')
    return config


def install(config):
    print('\n== Bibliothèques Python ==')
    if not VENV.exists():
        run(sys.executable, '-m', 'venv', ROOT / '.venv')
    files = ['-r', ROOT / 'requirements.txt']
    if config['device'] == 'cuda':
        files += ['-r', ROOT / 'requirements-cuda.txt']
    run(VENV, '-m', 'pip', 'install', '-q', *files)


def models(config):
    print('\n== Modèles de voix et d\'écoute ==')
    piper = ROOT / 'models' / 'piper'
    if not (piper / f"{config['voice']}.onnx").exists():
        piper.mkdir(parents=True, exist_ok=True)
        run(VENV, '-m', 'piper.download_voices', config['voice'], '--download-dir', piper)
    whisper = ROOT / 'models' / 'whisper'
    marker = whisper / 'name.txt'
    if not (whisper / 'model.bin').exists() or (marker.exists() and marker.read_text() != config['whisper']):
        print("Téléchargement de la reconnaissance vocale (environ 1,6 Go pour large-v3-turbo)...")
        run(VENV, '-c', 'import sys; from faster_whisper import download_model; '
            'download_model(sys.argv[1], output_dir=sys.argv[2])', config['whisper'], whisper)
        marker.write_text(config['whisper'])


def ollama(config):
    print('\n== Ollama ==')
    local = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs' / 'Ollama' / 'ollama.exe'
    program = shutil.which('ollama') or (str(local) if local.exists() else None)
    if not program:
        sys.exit('Ollama est introuvable : installe-le depuis https://ollama.com/download puis relance.')
    listed = subprocess.run([program, 'list'], capture_output=True, text=True, encoding='utf-8')
    if config['model'] not in listed.stdout and ask(f"Télécharger le modèle {config['model']} (plusieurs Go) (o/n)", True):
        run(program, 'pull', config['model'])


def card():
    """Le même code secret sur le PC et sur la carte. Il n'est jamais affiché."""
    print('\n== Code secret et carte SD ==')
    token = ROOT / 'token.txt'
    if not token.exists():
        token.write_text(secrets.token_hex(16), encoding='ascii')
    drive = ask('Lettre de la carte SD du Cardputer (vide : plus tard)', '')
    if not drive:
        print('À faire : copier token.txt dans /zab/assistant/ sur la carte (ou relancer setup.py).')
        return
    root = Path(drive.rstrip(':\\/') + ':/') if os.name == 'nt' else Path(drive)
    if not root.exists():
        print(f'{root} est introuvable : relance setup.py avec la carte branchée.')
        return
    (root / 'zab' / 'assistant').mkdir(parents=True, exist_ok=True)
    shutil.copy(token, root / 'zab' / 'assistant' / 'token.txt')
    print('Code secret copié sur la carte.')


def shortcut():
    if os.name != 'nt' or not ask('Créer un raccourci sur le bureau (o/n)', False):
        return
    script = ("$s = (New-Object -ComObject WScript.Shell).CreateShortcut("
              "[Environment]::GetFolderPath('Desktop') + '\\Serveur Assistant Cardputer.lnk'); "
              "$s.TargetPath = $env:ZAB_BAT; $s.WorkingDirectory = $env:ZAB_DIR; $s.Save()")
    subprocess.run(['powershell', '-NoProfile', '-Command', script], check=True,
                   env={**os.environ, 'ZAB_BAT': str(ROOT / 'start.bat'), 'ZAB_DIR': str(ROOT)})


if __name__ == '__main__':
    if sys.version_info < (3, 10):
        sys.exit('Python 3.10 ou plus récent est nécessaire.')
    config = configure()
    install(config)
    models(config)
    ollama(config)
    card()
    shortcut()
    print('\nTerminé. Lance start.bat, puis ouvre Assistant sur le Cardputer.')
