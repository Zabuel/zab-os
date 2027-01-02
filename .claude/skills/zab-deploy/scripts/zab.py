#!/usr/bin/env python
"""Compile zab-os et l'installe sur le Cardputer par le cable USB, sans toucher a M5Launcher.

  zab.py status            partitions et version installee (lecture seule)
  zab.py build             compile et met a jour zab-os.bin
  zab.py deploy            build, installation, verification, copie sur la carte SD
  zab.py sd ls DOSSIER     contenu de la carte SD
  zab.py sd get SRC DEST   carte -> PC
  zab.py sd put SRC DEST   PC -> carte

A lancer avec le Python de PlatformIO (pyserial et esptool y sont).
"""
import argparse, hashlib, os, shutil, struct, subprocess, sys, tempfile, time, zlib
from pathlib import Path

import serial
from serial.tools import list_ports

ROOT = Path(__file__).resolve().parents[4]
HOME = Path.home() / '.platformio'
ESPTOOL = HOME / 'packages' / 'tool-esptoolpy' / 'esptool.py'
PIO = HOME / 'penv' / 'Scripts' / 'pio.exe'
FIRMWARE = ROOT / 'firmware' / '.pio' / 'build' / 'cardputer' / 'firmware.bin'
CARD_COPY = '/_favFirmware/Zabuel/zab-os.bin'
TABLE_AT, TABLE_SIZE, OTADATA_AT = 0x8000, 0x1000, 0xE000
APP, OTA_0, ALIGN = 0, 0x10, 0x10000
ENTRY = struct.Struct('<2sBBII16sI')


def die(message):
    sys.exit('ERREUR : ' + message)


def find_port():
    ports = [p.device for p in list_ports.comports() if p.vid == 0x303A and p.pid == 0x1001]
    if not ports:
        die("Cardputer introuvable. Branche-le, et s'il est en USB Drive ou en clavier/souris USB, "
            "quitte avec Esc (Fn + Esc dans Keyboard).")
    if len(ports) > 1:
        die('plusieurs cartes ESP32 branchees : ' + ', '.join(ports))
    return ports[0]


# ------------------------------------------------------------------ esptool

def esptool(port, *args):
    command = [sys.executable, str(ESPTOOL), '--chip', 'esp32s3', '--port', port, *map(str, args)]
    result = subprocess.run(command, capture_output=True, text=True, errors='replace')
    if result.returncode:
        die('esptool : ' + (result.stdout + result.stderr)[-800:])
    return result.stdout


def read_flash(port, address, size):
    with tempfile.TemporaryDirectory() as folder:
        out = Path(folder) / 'part.bin'
        esptool(port, 'read_flash', hex(address), hex(size), out)
        return out.read_bytes()


def write_flash(port, *blocks):
    """blocks : (adresse, octets), ecrits en un seul appel pour ne pas redemarrer entre eux"""
    with tempfile.TemporaryDirectory() as folder:
        pairs = []
        for address, data in blocks:
            source = Path(folder) / f'{address:x}.bin'
            source.write_bytes(data)
            pairs += [hex(address), source]
        esptool(port, '--baud', 921600, 'write_flash', *pairs)


def flash_size(port):
    for line in esptool(port, 'flash_id').splitlines():
        if 'Detected flash size' in line:
            return int(line.split(':')[1].strip().rstrip('MB')) * 1024 * 1024
    die('taille de la flash inconnue')


# ------------------------------------------------------- table des partitions

def parse_table(data):
    parts = []
    for i in range(0, len(data), 32):
        magic, kind, sub, offset, size, label, flags = ENTRY.unpack(data[i:i + 32])
        if magic != b'\xaa\x50':
            break
        parts.append(dict(kind=kind, sub=sub, offset=offset, size=size, flags=flags,
                          label=label.split(b'\0')[0].decode()))
    if not parts:
        die('table des partitions illisible')
    return parts


def build_table(parts):
    body = b''.join(ENTRY.pack(b'\xaa\x50', p['kind'], p['sub'], p['offset'], p['size'],
                               p['label'].encode(), p['flags'])
                    for p in sorted(parts, key=lambda p: p['offset']))
    body += b'\xeb\xeb' + b'\xff' * 14 + hashlib.md5(body).digest()
    return body + b'\xff' * (TABLE_SIZE - len(body))


def is_zab(part):
    return part['kind'] == APP and part['label'].lower().startswith('zabos')


def active_slot(port, parts):
    """Numero de l'application OTA que le demarrage choisit, ou None."""
    data = read_flash(port, OTADATA_AT, 0x2000)
    sequences = []
    for base in (0, 0x1000):
        sequence, crc = struct.unpack('<I20xxxxxI', data[base:base + 32])
        if sequence != 0xFFFFFFFF and crc == zlib.crc32(struct.pack('<I', sequence), 0xFFFFFFFF):
            sequences.append(sequence)
    count = sum(1 for p in parts if p['kind'] == APP and OTA_0 <= p['sub'] < 0x20)
    return (max(sequences) - 1) % count if sequences and count else None


def plan(parts, image_size, flash):
    """Nouvelle table (ou None si inchangee) et partition ou ecrire."""
    parts = [dict(p) for p in parts]
    found = [p for p in parts if is_zab(p)]
    changed = False
    if found:
        target = found[0]
        for extra in found[1:]:  # doublons laisses par des installations successives
            parts.remove(extra)
            changed = True
    else:
        if any(p['kind'] == APP and OTA_0 <= p['sub'] < 0x20 for p in parts):
            die("zab-os n'est pas installe et un autre firmware occupe la place : "
                'supprime-le avec M5Launcher, ou installe zab-os avec lui une premiere fois.')
        start = max(p['offset'] + p['size'] for p in parts)
        start = (start + ALIGN - 1) // ALIGN * ALIGN
        target = dict(kind=APP, sub=OTA_0, offset=start, size=0, flags=0, label='zabos0')
        parts.append(target)
        changed = True
    needed = (image_size + ALIGN - 1) // ALIGN * ALIGN
    if needed > target['size']:
        following = [p['offset'] for p in parts if p['offset'] > target['offset']]
        limit = min(following) if following else flash
        room = limit - target['offset']
        if needed > room:
            die(f'pas assez de place : {needed} octets demandes, {room} disponibles')
        target['size'] = min(needed + 2 * ALIGN, room)  # un peu de marge
        changed = True
    return (parts if changed else None), target


# ----------------------------------------------------------------- port serie

class Link:
    """Dialogue avec zab-os, sans redemarrer le Cardputer a l'ouverture du port."""

    def __init__(self, wait=30):
        deadline = time.time() + wait
        last = 'aucune reponse'
        while time.time() < deadline:
            try:
                self.port = serial.Serial()
                self.port.port = find_port()
                self.port.baudrate, self.port.timeout = 115200, 1
                self.port.dtr = self.port.rts = False
                self.port.open()
                self.port.reset_input_buffer()
                self.port.write(b'ZAB PING\n')
                answer = self.line(2)
                if answer.startswith('PONG '):
                    self.version = answer[5:]
                    return
                self.port.close()
            except (serial.SerialException, SystemExit) as error:
                last = str(error)
            time.sleep(1)
        die('zab-os ne repond pas (il doit etre sur le menu principal, version avec acces serie). ' + last)

    def line(self, timeout=10):
        end = time.time() + timeout
        while time.time() < end:
            raw = self.port.readline()
            if raw.startswith(b'ZAB> '):
                return raw[5:].decode(errors='replace').strip()
        return ''

    def command(self, text):
        self.port.write(f'ZAB {text}\n'.encode())
        answer = self.line()
        while answer.startswith('PONG '):  # reponse en retard : le Cardputer demarrait encore
            answer = self.line()
        if not answer or answer.startswith('ERR'):
            die(f'{text} : {answer or "pas de reponse"}')
        return answer

    def ls(self, path):
        answer = self.command(f'LS {path}')
        while answer and answer != 'OK':
            print(answer)
            answer = self.line()

    def get(self, source, target):
        _, size, crc = self.command(f'GET {source}').split()
        data = bytearray()
        while len(data) < int(size):
            chunk = self.port.read(min(4096, int(size) - len(data)))
            if not chunk:
                die('transfert interrompu')
            data += chunk
        if zlib.crc32(data) != int(crc):
            die('fichier recu abime')
        Path(target).write_bytes(data)
        print(f'{source} -> {target} ({size} octets)')

    def put(self, source, target):
        data = Path(source).read_bytes()
        if self.command(f'PUT {len(data)} {target}') != 'GO':
            die('envoi refuse')
        for i in range(0, len(data), 1024):
            self.port.write(data[i:i + 1024])
            if self.line() != 'ACK':
                die('transfert interrompu')
        answer = self.line(20)
        if answer != f'OK {zlib.crc32(data)}':
            die('copie non verifiee : ' + answer)
        print(f'{source} -> carte:{target} ({len(data)} octets, verifie)')


# ------------------------------------------------------------------ commandes

def build():
    FIRMWARE.unlink(missing_ok=True)
    environment = dict(os.environ, PYTHONIOENCODING='utf-8')
    result = subprocess.run([str(PIO), 'run', '-d', str(ROOT / 'firmware')], capture_output=True,
                            text=True, errors='replace', env=environment)
    if result.returncode or not FIRMWARE.exists():
        die('compilation\n' + '\n'.join((result.stdout + result.stderr).splitlines()[-30:]))
    shutil.copy2(FIRMWARE, ROOT / 'zab-os.bin')
    print(f'compile : zab-os.bin, {FIRMWARE.stat().st_size} octets')


def status():
    port = find_port()
    parts = parse_table(read_flash(port, TABLE_AT, TABLE_SIZE))
    slot = active_slot(port, parts)
    for p in parts:
        note = ''
        if is_zab(p):
            note = '  <- zab-os'
        if p['kind'] == APP and slot is not None and p['sub'] == OTA_0 + slot:
            note += ' (demarre)'
        print(f"{p['label']:10} type={p['kind']} sub=0x{p['sub']:02x} "
              f"0x{p['offset']:06x} + 0x{p['size']:06x}{note}")
    esptool(port, 'run')


def deploy(copy_to_card):
    build()
    image = FIRMWARE.read_bytes()
    if image[:1] != b'\xe9':
        die("le fichier compile n'est pas une image d'application")
    port = find_port()
    raw = read_flash(port, TABLE_AT, TABLE_SIZE)
    parts = parse_table(raw)
    table, target = plan(parts, len(image), flash_size(port))
    installed = any(is_zab(p) for p in parts)
    print(('zab-os deja installe' if installed else 'zab-os absent') +
          f" : ecriture en 0x{target['offset']:06x} (place 0x{target['size']:06x})")
    blocks = [(target['offset'], image)]
    if table:
        if build_table(parts) != raw:
            die("la table des partitions lue n'est pas reproduite a l'identique : rien n'a ete ecrit")
        backup = ROOT / 'firmware' / '.pio' / 'partitions.before.bin'
        backup.write_bytes(raw)
        blocks.append((TABLE_AT, build_table(table)))
        print(f"table des partitions agrandie a 0x{target['size']:06x} (ancienne : {backup})")
    if not installed:  # faire demarrer la nouvelle partition
        sequence = struct.pack('<I', 1)
        entry = sequence + b'\xff' * 24 + struct.pack('<I', zlib.crc32(sequence, 0xFFFFFFFF))
        blocks.append((OTADATA_AT, entry + b'\xff' * (0x2000 - len(entry))))
    write_flash(port, *blocks)
    esptool(port, 'run')

    link = Link(wait=45)
    expected = image[0xB0:0xB8].hex()  # empreinte inscrite dans l'image
    if not link.version.startswith(expected):
        die(f'le Cardputer tourne encore sur une autre version ({link.version}, attendu {expected})')
    print('installe et demarre : version ' + expected)
    if copy_to_card:
        link.put(ROOT / 'zab-os.bin', CARD_COPY)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('status')
    commands.add_parser('build')
    commands.add_parser('deploy').add_argument('--no-card', action='store_true',
                                               help='ne pas copier zab-os.bin sur la carte')
    sd = commands.add_parser('sd')
    sd.add_argument('action', choices=['ls', 'get', 'put'])
    sd.add_argument('paths', nargs='+')
    args = parser.parse_args()
    if args.command == 'build':
        build()
    elif args.command == 'status':
        status()
    elif args.command == 'deploy':
        deploy(not args.no_card)
    else:
        if len(args.paths) != (1 if args.action == 'ls' else 2):
            die('usage : sd ls DOSSIER | sd get SRC DEST | sd put SRC DEST')
        getattr(Link(), args.action)(*args.paths)


if __name__ == '__main__':
    main()
