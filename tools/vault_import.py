#!/usr/bin/env python3
"""Gere le coffre du Cardputer : export Bitwarden (JSON), saisie a la main, envoi par le cable.

La fenetre est coffre/ZabOSCoffre.exe, qui lance ce script avec « --serve ». « --test » verifie tout sur des donnees inventees.
Les mots de passe ne sont jamais ecrits en clair, ni affiches.

Format du coffre (entiers petit-boutiens), lu par le Cardputer :
  entete : "ZVLT", version (1 octet), iterations (u32), sel (16 octets)
  index  : longueur (u32), puis un bloc chiffre ; par entree : nom, 0, position (u32), taille (u32)
  entrees: un bloc chiffre chacune ; identifiant, 0, mot de passe, 0, secret 2FA, 0, adresse, 0
Un bloc = iv (12) + texte chiffre + sceau (16), en AES-256-GCM. La cle vient de la phrase secrete par
PBKDF2-SHA256. L'entete est authentifie avec chaque bloc, et le numero de l'entree avec le sien : le Cardputer
n'a ainsi qu'un mot de passe en clair en memoire a la fois.
"""
import base64, hashlib, hmac, json, os, struct, subprocess, sys, tempfile
from pathlib import Path

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives import hashes, padding
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.kdf.hkdf import HKDFExpand

ITERATIONS = 100_000   # quelques secondes sur le Cardputer
MIN_PASSPHRASE = 14
MAX_ENTRIES = 1000
LIMITS = {'name': 60, 'user': 128, 'password': 128, 'totp': 200, 'url': 128}
# Ce que le Cardputer sait taper : les caracteres de la page 1252 de Windows (accents d'Europe de l'Ouest
# compris). Ceux que le clavier du PC n'a pas sont envoyes par code Alt, sous Windows
TYPEABLE = {chr(c) for c in range(32, 127)} | set(bytes(range(128, 256)).decode('cp1252', 'ignore'))


class VaultError(Exception):
    pass


# ---------------------------------------------------------------- l'export Bitwarden

def _open_string(text, enc_key, mac_key):
    """Une chaine chiffree de Bitwarden : « 2.iv|texte|sceau » (AES-256-CBC puis HMAC-SHA256)."""
    kind, _, rest = text.partition('.')
    if kind != '2':
        raise VaultError('Format de chiffrement Bitwarden non pris en charge.')
    iv, data, mac = (base64.b64decode(part) for part in rest.split('|'))
    if not hmac.compare_digest(hmac.new(mac_key, iv + data, hashlib.sha256).digest(), mac):
        raise VaultError("Mot de passe de l'export incorrect.")
    decryptor = Cipher(algorithms.AES(enc_key), modes.CBC(iv)).decryptor()
    unpadder = padding.PKCS7(128).unpadder()
    plain = unpadder.update(decryptor.update(data) + decryptor.finalize()) + unpadder.finalize()
    return plain.decode('utf-8')


def _bitwarden_keys(export, password):
    secret, salt = password.encode('utf-8'), export['salt'].encode('utf-8')
    if export['kdfType'] == 0:
        master = hashlib.pbkdf2_hmac('sha256', secret, salt, export['kdfIterations'], 32)
    elif export['kdfType'] == 1:
        from cryptography.hazmat.primitives.kdf.argon2 import Argon2id
        master = Argon2id(salt=hashlib.sha256(salt).digest(), length=32, iterations=export['kdfIterations'],
                          lanes=export.get('kdfParallelism') or 4,
                          memory_cost=(export.get('kdfMemory') or 64) * 1024).derive(secret)
    else:
        raise VaultError('Derivation de cle Bitwarden inconnue.')
    return [HKDFExpand(hashes.SHA256(), 32, info).derive(master) for info in (b'enc', b'mac')]


def read_export(text, password=''):
    """Le contenu de l'export, chiffre par mot de passe ou non."""
    try:
        export = json.loads(text)
    except ValueError:
        raise VaultError("Ce fichier n'est pas un export JSON de Bitwarden.")
    if export.get('encrypted'):
        if not export.get('passwordProtected'):
            raise VaultError("Export « limite au compte » : refais-le en « protege par mot de passe ».")
        enc_key, mac_key = _bitwarden_keys(export, password)
        _open_string(export['encKeyValidation_DO_NOT_EDIT'], enc_key, mac_key)  # le mot de passe est-il bon ?
        export = json.loads(_open_string(export['data'], enc_key, mac_key))
    if 'items' not in export:
        raise VaultError("Aucune entree : ce n'est pas un export de coffre Bitwarden.")
    return export


def logins(export):
    """Les identifiants a garder, et les noms de ceux que le clavier du Cardputer ne saurait pas taper."""
    kept, skipped = [], []
    for item in export['items']:
        login = item.get('login')
        if item.get('type') != 1 or not login or item.get('deletedDate'):
            continue
        uris = login.get('uris') or []
        entry = {'name': item.get('name') or '?', 'user': login.get('username') or '',
                 'password': login.get('password') or '', 'totp': login.get('totp') or '',
                 'url': (uris[0].get('uri') or '') if uris else ''}
        typed = entry['user'] + entry['password']
        if (any(c not in TYPEABLE for c in typed) or '\0' in ''.join(entry.values())
                or any(len(entry[k].encode()) > LIMITS[k] for k in ('user', 'password', 'totp'))):
            skipped.append(entry['name'])
            continue
        for k in ('name', 'url'):
            entry[k] = entry[k].encode()[:LIMITS[k]].decode('utf-8', 'ignore')
        kept.append(entry)
    kept.sort(key=lambda e: e['name'].lower())
    if len(kept) > MAX_ENTRIES:
        raise VaultError(f'Trop d\'entrees ({len(kept)}) : {MAX_ENTRIES} au plus.')
    return kept, skipped


# ---------------------------------------------------------------- le coffre du Cardputer

def _key(passphrase, salt, iterations):
    return hashlib.pbkdf2_hmac('sha256', passphrase.encode('ascii'), salt, iterations, 32)


def _seal(cipher, data, aad):
    iv = os.urandom(12)
    return iv + cipher.encrypt(iv, data, aad)


def build_vault(entries, passphrase, iterations=ITERATIONS):
    if len(passphrase) < MIN_PASSPHRASE or any(not ' ' <= c <= '~' or c == '`' for c in passphrase):  # ` : la touche Esc
        raise VaultError(f'Phrase secrete : {MIN_PASSPHRASE} caracteres au moins, sans accents ni ` (4 ou 5 mots).')
    salt = os.urandom(16)
    header = b'ZVLT' + struct.pack('<BI', 1, iterations) + salt
    cipher = AESGCM(_key(passphrase, salt, iterations))
    index, body = b'', b''
    for number, entry in enumerate(entries):
        plain = b''.join(entry[k].encode() + b'\0' for k in ('user', 'password', 'totp', 'url'))
        block = _seal(cipher, plain, header + struct.pack('<I', number))
        index += entry['name'].encode() + b'\0' + struct.pack('<II', len(body), len(block))
        body += block
    sealed = _seal(cipher, index, header)
    return header + struct.pack('<I', len(sealed)) + sealed + body


def open_vault(blob, passphrase):
    """La lecture que fera le Cardputer : sert a verifier le fichier produit."""
    header, iterations = blob[:25], struct.unpack_from('<I', blob, 5)[0]
    cipher = AESGCM(_key(passphrase, header[9:25], iterations))
    size = struct.unpack_from('<I', blob, 25)[0]
    sealed, body = blob[29:29 + size], blob[29 + size:]
    index = cipher.decrypt(sealed[:12], sealed[12:], header)
    entries, at = [], 0
    while at < len(index):
        end = index.index(b'\0', at)
        offset, length = struct.unpack_from('<II', index, end + 1)
        block = body[offset:offset + length]
        plain = cipher.decrypt(block[:12], block[12:], header + struct.pack('<I', len(entries)))
        values = [v.decode() for v in plain.split(b'\0')[:4]]
        entries.append(dict(zip(('user', 'password', 'totp', 'url'), values), name=index[at:end].decode()))
        at = end + 9
    return entries


# ---------------------------------------------------------------- fusion du coffre de la carte et de l'export

FIELDS = ('name', 'user', 'password', 'totp', 'url')


def refusal(entry):
    """Pourquoi le Cardputer ne pourrait pas prendre cette entree ; None si elle convient."""
    if not entry['name']:
        return 'Il faut un nom.'
    if any(c not in TYPEABLE for c in entry['user'] + entry['password']):
        return 'Identifiant ou mot de passe : un caractère que le Cardputer ne sait pas taper.'
    if '\0' in ''.join(entry.values()):
        return 'Caractère interdit.'
    labels = {'name': 'Nom', 'user': 'Identifiant', 'password': 'Mot de passe', 'totp': 'Secret 2FA', 'url': 'Adresse'}
    for key, limit in LIMITS.items():
        if len(entry[key].encode()) > limit:
            return f'{labels[key]} trop long ({limit} au plus).'
    return None


def merge(rows, entries, source):
    """Ajoute les entrees d'une source (« card » ou « export ») ; le meme nom, identifiant et adresse font la
    meme entree."""
    def same(a, b):
        return all(a[k] == b[k] for k in ('name', 'user', 'url'))

    keys = [current(row) for row in rows]  # avant d'oublier l'ancienne lecture
    for row in rows:
        row[source] = None
    for entry in entries:
        for row, key in zip(rows, keys):
            if row[source] is None and same(key, entry):
                row[source] = entry
                break
        else:
            row = {'card': None, 'export': None, 'edited': None, 'checked': False}
            row[source] = entry
            rows.append(row)
            keys.append(entry)
        if source == 'card':
            row['checked'] = True  # deja sur le Cardputer
    rows[:] = [r for r in rows if r['card'] or r['export'] or r['edited']]
    rows.sort(key=lambda r: current(r)['name'].lower())


def current(row):
    """La version qui partira sur le Cardputer : la saisie a la main, sinon Bitwarden, sinon la carte."""
    return row['edited'] or row['export'] or row['card']


def state(row, export_read):
    if row['edited']:
        return 'modifié à la main' if row['card'] or row['export'] else 'ajouté à la main'
    if row['card'] and row['export']:
        return 'dans le coffre' if row['card'] == row['export'] else 'modifié'
    if row['card']:
        return 'coffre seulement' if export_read else 'dans le coffre'
    return 'nouveau'


# ---------------------------------------------------------------- le transfert par le cable

ZAB = Path(__file__).resolve().parents[1] / '.claude' / 'skills' / 'zab-deploy' / 'scripts' / 'zab.py'
PIO_PYTHON = Path.home() / '.platformio' / 'penv' / 'Scripts' / 'python.exe'
CARD_PATH = '/zab/vault/vault.zvault'


def cable(*args):
    """Lit ou ecrit la carte avec zab.py, lance par le Python de PlatformIO (il a pyserial). Seul le coffre
    chiffre passe par la."""
    if not PIO_PYTHON.exists() or not ZAB.exists():
        raise VaultError('PlatformIO ou zab.py est introuvable : le transfert par le câble est impossible.')
    try:
        result = subprocess.run([str(PIO_PYTHON), str(ZAB), 'sd', *args], capture_output=True, text=True,
                                encoding='utf-8', errors='replace', timeout=180,
                                env=dict(os.environ, PYTHONIOENCODING='utf-8'),
                                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    except subprocess.TimeoutExpired:
        raise VaultError('Le Cardputer ne répond pas.')
    if result.returncode:
        message = (result.stderr or result.stdout).strip().splitlines()[-1:]
        if message and 'no such file' in message[0]:
            raise VaultError('Il n\'y a pas encore de coffre sur la carte.')
        raise VaultError('\n'.join(message) or 'Transfert impossible.')


def read_card():
    with tempfile.TemporaryDirectory() as folder:
        target = Path(folder) / 'vault.zvault'
        cable('get', CARD_PATH, str(target))
        return target.read_bytes()


def write_card(blob):
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / 'vault.zvault'
        source.write_bytes(blob)
        cable('put', str(source), CARD_PATH)


# ---------------------------------------------------------------- le service de la fenetre (coffre/ZabOSCoffre.exe)

class Session:
    """Ce que la fenetre affiche et demande. Tout reste en memoire ; seul le coffre chiffre est ecrit."""

    def __init__(self):
        self.rows, self.next_id = [], 1
        self.passphrase, self.card_read, self.export_read = None, False, False
        self.card_blob = self.out = None

    def view(self):
        for row in self.rows:
            if 'id' not in row:
                row['id'], self.next_id = self.next_id, self.next_id + 1
        return {'rows': [{'id': r['id'], 'name': current(r)['name'], 'user': current(r)['user'], 'url': current(r)['url'],
                          'totp': bool(current(r)['totp']), 'state': state(r, self.export_read), 'checked': r['checked']}
                         for r in self.rows],
                'card_read': self.card_read, 'removed': sum(1 for r in self.rows if r['card'] and not r['checked'])}

    def row(self, number):
        return next(r for r in self.rows if r['id'] == number)

    def handle(self, request):
        """La reponse a une demande ; « need » : ce qu'il faut saisir avant de la refaire."""
        op = request['op']
        if op == 'card_read':
            self.card_blob = read_card()
            return {'need': 'card_passphrase'}
        if op == 'card_open':
            try:
                entries = open_vault(self.card_blob, request['passphrase'])
            except Exception:
                raise VaultError('Phrase secrète incorrecte, ou coffre abîmé.')
            merge(self.rows, entries, 'card')
            self.passphrase, self.card_read = request['passphrase'], True
        elif op == 'export':
            with open(request['path'], encoding='utf-8-sig') as file:
                text = file.read()
            try:
                export = read_export(text, request.get('password') or '')
            except VaultError:
                if request.get('password') is None:
                    return {'need': 'export_password'}
                raise
            entries, skipped = logins(export)
            merge(self.rows, entries, 'export')
            self.export_read = True
            return {'skipped': skipped[:20]}
        elif op == 'check':
            for number in request['ids']:
                self.row(number)['checked'] = request['value']
        elif op == 'get':
            return {'entry': current(self.row(request['id']))}
        elif op == 'save':
            new = {key: request['entry'][key] for key in FIELDS}
            problem = refusal(new)
            if problem:
                raise VaultError(problem)
            if request.get('id') is None:
                self.rows.append({'card': None, 'export': None, 'edited': new, 'checked': True})
            elif new != current(self.row(request['id'])):
                self.row(request['id'])['edited'] = new
        elif op == 'delete':
            self.rows.remove(self.row(request['id']))
        elif op == 'send':
            entries = [current(r) for r in self.rows if r['checked']]
            if not entries:
                raise VaultError('Aucune entrée cochée.')
            phrase = self.passphrase or request.get('passphrase')
            if not phrase:
                return {'need': 'new_passphrase'}
            self.out = None
            blob = build_vault(entries, phrase)
            if open_vault(blob, phrase) != entries:
                raise VaultError("Vérification du coffre ratée : rien n'a été envoyé.")
            self.out = blob
            write_card(blob)
            self.passphrase, self.card_read, self.export_read = phrase, True, False
            self.rows = [dict(r, card=current(r), export=None, edited=None) for r in self.rows if r['checked']]
            return {'sent': len(entries)}
        elif op == 'save_file':  # quand le cable n'a pas marche
            Path(request['path']).write_bytes(self.out)
        elif op != 'list':
            raise VaultError('Demande inconnue.')
        return {}


def serve():
    """Une demande JSON par ligne sur l'entree, une reponse JSON par ligne sur la sortie."""
    session = Session()
    for line in sys.stdin.buffer:
        try:
            answer = session.handle(json.loads(line.decode('utf-8-sig')))
        except (VaultError, OSError) as error:
            answer = {'error': str(error), 'can_save': session.out is not None}
        except Exception as error:  # jamais le contenu d'une entree dans un message
            answer = {'error': f'Erreur inattendue ({type(error).__name__}).'}
        answer['view'] = session.view()
        sys.stdout.write(json.dumps(answer) + '\n')  # echappe tout ce qui n'est pas ASCII
        sys.stdout.flush()


# ---------------------------------------------------------------- verification

def self_test():
    from cryptography.hazmat.primitives.kdf.argon2 import Argon2id  # noqa: F401
    items = [{'type': 1, 'name': 'Zeta', 'login': {'username': 'demo', 'password': 'Faux-Mdp-1!', 'totp': 'JBSWY3DPEHPK3PXP',
                                                  'uris': [{'uri': 'https://example.test'}]}},
             {'type': 1, 'name': 'alpha', 'login': {'username': 'a@example.test', 'password': 'x'}},
             {'type': 1, 'name': 'accent', 'login': {'username': 'b', 'password': 'Ω'}},
             {'type': 1, 'name': 'symboles', 'login': {'username': 'c', 'password': ''.join(sorted(TYPEABLE - {chr(0xad)}))[:60]}},
             {'type': 2, 'name': 'note'}]
    plain = json.dumps({'encrypted': False, 'items': items})

    def protected(kdf):
        export = {'encrypted': True, 'passwordProtected': True, 'salt': base64.b64encode(os.urandom(16)).decode(),
                  'kdfType': kdf, 'kdfIterations': 1000 if kdf == 0 else 2, 'kdfMemory': 16, 'kdfParallelism': 1}
        enc_key, mac_key = _bitwarden_keys(export, 'export-pass')

        def seal(text):
            iv, padder = os.urandom(16), padding.PKCS7(128).padder()
            enc = Cipher(algorithms.AES(enc_key), modes.CBC(iv)).encryptor()
            data = enc.update(padder.update(text.encode()) + padder.finalize()) + enc.finalize()
            mac = hmac.new(mac_key, iv + data, hashlib.sha256).digest()
            return '2.' + '|'.join(base64.b64encode(p).decode() for p in (iv, data, mac))

        export['encKeyValidation_DO_NOT_EDIT'], export['data'] = seal('check'), seal(plain)
        return json.dumps(export)

    for text, password in ((plain, ''), (protected(0), 'export-pass'), (protected(1), 'export-pass')):
        entries, skipped = logins(read_export(text, password))
        assert [e['name'] for e in entries] == ['alpha', 'symboles', 'Zeta'] and skipped == ['accent']
        blob = build_vault(entries, 'quatre mots de test', 1000)
        assert open_vault(blob, 'quatre mots de test') == entries
        assert b'Faux-Mdp' not in blob and b'Zeta' not in blob and b'example' not in blob
    for bad in (lambda: read_export(protected(0), 'mauvais'), lambda: build_vault(entries, 'court')):
        try:
            bad()
        except VaultError:
            continue
        raise AssertionError('une erreur etait attendue')
    for damaged in (blob[:-1] + bytes([blob[-1] ^ 1]), blob[:9] + bytes([blob[9] ^ 1]) + blob[10:]):
        try:
            open_vault(damaged, 'quatre mots de test')
        except InvalidTag:
            continue
        raise AssertionError('un coffre abime a ete accepte')
    rows = []
    old = dict(entries[0], password='ancien')
    manual = {'name': 'Portail', 'user': '', 'password': '1234', 'totp': '', 'url': ''}
    merge(rows, [old, manual], 'card')
    merge(rows, entries, 'export')
    found = {current(r)['name']: (state(r, True), r['checked']) for r in rows}
    assert found == {'alpha': ('modifié', True), 'symboles': ('nouveau', False), 'Zeta': ('nouveau', False),
                     'Portail': ('coffre seulement', True)}, found
    assert next(current(r) for r in rows if current(r)['name'] == 'alpha') == entries[0]
    merge(rows, entries, 'export')  # relire ne double rien
    assert len(rows) == 4
    assert refusal(manual) is None and refusal(dict(manual, password='Ω')) and refusal(dict(manual, name=''))
    global read_card, write_card
    card = []
    read_card, write_card = lambda: card[-1], card.append
    session = Session()

    def ask(**request):
        answer = session.handle(request)
        return answer, session.view()

    entry = {'name': 'main', 'user': 'u', 'password': 'p', 'totp': '', 'url': ''}
    assert ask(op='save', entry=entry)[1]['rows'][0]['state'] == 'ajouté à la main'
    assert ask(op='send')[0] == {'need': 'new_passphrase'}
    assert ask(op='send', passphrase='quatre mots de test')[0] == {'sent': 1}
    session = Session()
    assert ask(op='card_read')[0] == {'need': 'card_passphrase'}
    view = ask(op='card_open', passphrase='quatre mots de test')[1]
    assert view['card_read'] and view['rows'][0]['name'] == 'main' and 'password' not in view['rows'][0]
    number = view['rows'][0]['id']
    assert ask(op='check', ids=[number], value=False)[1]['removed'] == 1
    assert ask(op='get', id=number)[0]['entry'] == entry
    assert ask(op='delete', id=number)[1]['rows'] == []
    print('OK : service, fusion, export en clair, PBKDF2 et Argon2id ; coffre relu, mauvais mot de passe et fichier abime refuses')


if __name__ == '__main__':
    if '--test' in sys.argv:
        self_test()
    elif '--serve' in sys.argv:
        serve()
    else:
        sys.exit('La fenetre : coffre\\ZabOSCoffre.exe (a construire avec coffre\\build.cmd).')
