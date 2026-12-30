#!/usr/bin/env python
"""Rassemble les traductions de firmware/i18n/*.txt dans firmware/src/i18n_table.h et les controle.

Lance avant chaque compilation par PlatformIO. A la main, pour le rapport complet :

  python firmware/i18n.py

Une ligne par texte : anglais|français|español|deutsch|日本語, avec les echappements du C (\\" \\n).
"#" commence un commentaire. Les espaces au debut et a la fin des textes comptent.
"""
import re, sys
from pathlib import Path

try:
    ROOT = Path(__file__).resolve().parent
except NameError:  # lance par PlatformIO (SCons)
    Import('env')  # noqa: F821
    ROOT = Path(env['PROJECT_DIR'])  # noqa: F821

LANGS = ('en', 'fr', 'es', 'de', 'ja')
FOLDERS = ('src', 'lib/CardputerWifi/src')
LITERAL = r'"(?:[^"\\\n]|\\.)*"'
MARKED = re.compile(r'\b(?:tr|N_|T)\(\s*((?:' + LITERAL + r'\s*)+)\)')
SPEC = re.compile(r'%[-+#0]*\d*(?:\.\d+)?(?:l|ll|z)?[sdiufxXc]')
ALLOWED = set(map(chr, range(0x20, 0x7F))) | set('ÀÁÂÄÇÈÉÊËÍÎÏÑÓÔÖÙÚÛÜßàáâäçèéêëíîïñóôöùúûü¿¡°')


def load():
    table, problems = {}, []
    for path in sorted((ROOT / 'i18n').glob('*.txt')):
        for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
            if not line.strip() or line.startswith('#'):
                continue
            where = f'{path.name}:{number}'
            fields = line.split('|')
            if len(fields) != len(LANGS) or not all(fields):
                problems.append(f'{where} : il faut {len(LANGS)} textes')
                continue
            if fields[0] in table and table[fields[0]] != fields:
                problems.append(f'{where} : deux traductions differentes de "{fields[0]}"')
            table[fields[0]] = fields
            for lang, text in zip(LANGS, fields):
                unknown = set(re.sub(r'\\.', '', text)) - (ALLOWED | set(widths()) if lang == 'ja' else ALLOWED)
                if unknown:
                    problems.append(f'{where} ({lang}) : caracteres absents des polices (relancer tools/make_fonts.py) {"".join(sorted(unknown))}')
                if SPEC.findall(text) != SPEC.findall(fields[0]):
                    problems.append(f'{where} ({lang}) : les %... different de l\'anglais')
    return table, problems


# textes traduits par la fonction qui les recoit : pas besoin de tr()
CALLS = re.compile(r'\b(?:drawHeader|drawFooter|drawHelp|showAndWait|selectFromList|app|folder|online|intro|again|noMemory|card|banner)\(')
WEB = re.compile(r'const char\* const WEB_LINES\[\]\s*=\s*\{(.*?)\};', re.S)
ARRAYS = re.compile(r'const char\*(?:\s*const)?\s+\w*(?:LINES|HELP|RULES)\w*\[[^\]]*\]\s*=\s*\{(.*?)\};', re.S)
TOKEN = re.compile(LITERAL + r'|[()]')


def joined(group):
    return ''.join(part[1:-1] for part in re.findall(LITERAL, group))


def arguments(source, start):
    """les litteraux d'un appel, jusqu'a sa parenthese fermante"""
    depth = 1
    for token in TOKEN.finditer(source, start):
        if token.group() == '(':
            depth += 1
        elif token.group() == ')':
            depth -= 1
            if not depth:
                return
        else:
            yield token.group()[1:-1], token.start()


web = set()  # textes de la page web


def scan():
    """(textes a traduire, textes d'aide, tous les litteraux, litteraux non marques)"""
    wanted, help_lines, everything, plain = {}, set(), set(), []
    web.clear()
    for folder in FOLDERS:
        for path in sorted((ROOT / folder).glob('*.[ch]*')):
            if path.name.startswith(('i18n', 'fonts_latin')):
                continue
            source = re.sub(r'(?m)^\s*//.*$', '', path.read_text(encoding='utf-8', errors='replace'))
            covered = []
            for match in MARKED.finditer(source):
                wanted.setdefault(joined(match.group(1)), path.name)
                covered.append(match.span())
            for match in WEB.finditer(source):  # textes de la page web : pas de limite de largeur
                for part in re.finditer(LITERAL, match.group(1)):
                    wanted.setdefault(part.group()[1:-1], path.name)
                    web.add(part.group()[1:-1])
                covered.append(match.span())
            for match in ARRAYS.finditer(source):
                for part in re.finditer(LITERAL, match.group(1)):
                    wanted.setdefault(part.group()[1:-1], path.name)
                    if part.group()[1:-1] not in web:
                        help_lines.add(part.group()[1:-1])
                covered.append(match.span())
            for match in CALLS.finditer(source):
                for text, at in arguments(source, match.end()):
                    if re.search(r'[A-Za-z]{2}', text) and not re.fullmatch(r'[a-z]+[A-Z]\w*', text):
                        wanted.setdefault(text, path.name)
                        covered.append((at, at + 1))
            for match in re.finditer(LITERAL, source):
                text = match.group()[1:-1]
                everything.add(text)
                if not any(a <= match.start() < b for a, b in covered):
                    line = source.count('\n', 0, match.start()) + 1
                    plain.append((text, f'{path.name}:{line}'))
    wanted.pop('', None)
    return wanted, help_lines, everything, plain


def widths():
    """largeur de chaque caractere dans la petite police"""
    source = (ROOT / 'src' / 'fonts_latin.cpp').read_text(encoding='utf-8')
    table = source.split('smallGlyphs[] PROGMEM = {')[1].split('};')[0]
    found = re.findall(r'\{\d+,\d+,\d+,(\d+),-?\d+,-?\d+\}', table)
    ranges = source.split('smallRanges[] = {')[1].split('};')[0]
    size = {}
    for start, end, base in re.findall(r'\{(\w+),(\w+),(\d+)\}', ranges):
        for code in range(int(start, 0), int(end, 0) + 1):
            size[chr(code)] = int(found[int(base) + code - int(start, 0)])
    return size


def check(table, help_lines):
    problems, size = [], widths()
    width = lambda text: sum(size.get(c, 0) for c in re.sub(r'\\(.)', r'\1', text))
    for key, fields in table.items():
        shortcut = re.match(r'(\S) : ', key)
        for lang, text in zip(LANGS, fields):
            if (text[0] == ' ') != (key[0] == ' ') or (text[-1] == ' ') != (key[-1] == ' '):
                problems.append(f'({lang}) espaces au bord differents : "{text}"')
            if shortcut and not text.startswith(shortcut.group(1) + ' : '):
                problems.append(f'({lang}) la touche a change : "{text}"')
            if ':' in key and re.search(r'[^ \d]:|:[^ /\\\d]', text) and not re.search(r'[^ \d]:|:[^ /\\\d]', key):
                problems.append(f'({lang}) il faut une espace avant et apres ":" : "{text}"')
            limit = 224 if key in help_lines else 232
            if width(text) > limit and key not in web:
                problems.append(f'({lang}) trop large ({width(text)} px sur {limit}) : "{text}"')
    return problems


def main(report):
    table, problems = load()
    rows = sorted(table.values(), key=lambda f: f[0].encode('utf-8').decode('unicode_escape').encode('latin-1'))
    quote = lambda text: f'"{text}"'
    out = ['// Fabrique par firmware/i18n.py a partir de firmware/i18n/*.txt : ne pas modifier a la main.',
           '#pragma once', '', f'constexpr int I18N_COUNT = {len(rows)};',
           f'static const char* const I18N_TABLE[I18N_COUNT][{len(LANGS)}] = {{']
    out += ['    {' + ', '.join(map(quote, row)) + '},' for row in rows] + ['};', '']
    target = ROOT / 'src' / 'i18n_table.h'
    text = '\n'.join(out)
    if not target.exists() or target.read_text(encoding='utf-8') != text:
        target.write_text(text, encoding='utf-8')
    wanted, help_lines, everything, plain = scan()
    problems += check(table, help_lines)
    missing = {text: where for text, where in wanted.items() if text not in table}
    if report:
        for key in sorted(set(table) - everything - set(wanted)):
            print(f'cle absente du code : {key}')
        for text, where in plain:
            if text in table:
                print(f'a verifier, traduit mais pas marque ({where}) : {text}')
        for text, where in sorted(missing.items(), key=lambda item: item[1]):
            print(f'sans traduction ({where}) : {text}')
    for problem in problems:
        print('i18n :', problem)
    print(f'i18n : {len(rows)} textes, {len(missing)} sans traduction, {len(problems)} problemes')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    sys.exit(main(True))
elif main(False):
    env.Exit(1)  # noqa: F821
