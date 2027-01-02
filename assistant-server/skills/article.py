"""Les flux de l'appli News du Cardputer : Pixel lit un article, ou les derniers titres.

Le Cardputer envoie « article », le lien, le titre et le résumé du flux. Le PC va chercher la page pour lire
l'article entier, et s'en tient au résumé quand elle est illisible (abonnés, page faite en JavaScript...).
Ce texte est seulement prononcé : il n'est jamais donné au modèle."""
import gzip
import http.client
import ipaddress
import re
import socket
import ssl
import urllib.parse
import urllib.request
import zlib
from html.parser import HTMLParser

import truststore

import lang

from . import Result

PRIORITY = 1  # « lis mes actualités » passe avant la recherche sur internet
MAX_PAGE = 2_000_000
MAX_SPOKEN = 8000  # une dizaine de minutes de voix


def public(url):
    """Une page du Web, jamais un appareil de la maison : l'adresse vient d'un flux écrit par un inconnu."""
    parts = urllib.parse.urlsplit(url)
    if parts.scheme not in ('http', 'https') or not parts.hostname:
        return False
    found = socket.getaddrinfo(parts.hostname, parts.port or 80, proto=socket.IPPROTO_TCP)
    return all(ipaddress.ip_address(one[4][0]).is_global for one in found)


class Checked(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, msg, headers, url):
        if not public(url):
            return None
        return super().redirect_request(request, fp, code, msg, headers, url)


def download(url):
    """Le HTML de la page, ou ''."""
    try:
        if not public(url):
            return ''
        request = urllib.request.Request(url, headers={'User-Agent': 'Mozilla/5.0 (compatible; zab-os)',
                                                       'Accept': 'text/html'})
        # Les certificats sont verifies par Windows : Python seul en refuse de valables (franceinfo)
        secure = urllib.request.HTTPSHandler(context=truststore.SSLContext(ssl.PROTOCOL_TLS_CLIENT))
        with urllib.request.build_opener(Checked, secure).open(request, timeout=8) as answer:
            if 'html' not in answer.headers.get('Content-Type', ''):
                return ''
            data = answer.read(MAX_PAGE)
            if answer.headers.get('Content-Encoding') == 'gzip':
                data = gzip.decompress(data)
            return data.decode(answer.headers.get_content_charset() or 'utf-8', 'replace')
    except (OSError, ValueError, LookupError, EOFError, http.client.HTTPException, zlib.error):
        return ''


class Paragraphs(HTMLParser):
    """Les paragraphes de la page, sans les menus ni les encadrés ; ceux de <article> à part."""
    SKIPPED = {'script', 'style', 'noscript', 'nav', 'aside', 'footer', 'header', 'form', 'figure', 'button'}

    def __init__(self):
        super().__init__()
        self.skipped, self.inside, self.current = 0, 0, None
        self.all, self.main = [], []

    def handle_starttag(self, tag, attrs):
        if tag in self.SKIPPED:
            self.skipped += 1
        elif tag == 'article':
            self.inside += 1
        elif tag == 'p':
            self.close_paragraph()
            if not self.skipped:
                self.current = []

    def handle_endtag(self, tag):
        if tag in self.SKIPPED:
            self.skipped = max(0, self.skipped - 1)
        elif tag == 'article':
            self.close_paragraph()
            self.inside = max(0, self.inside - 1)
        elif tag == 'p':
            self.close_paragraph()

    def handle_data(self, data):
        if self.current is not None and not self.skipped:
            self.current.append(data)

    def close_paragraph(self):
        if self.current is None:
            return
        text = ' '.join(''.join(self.current).split())
        self.current = None
        if len(text) >= 40:  # les légendes et les boutons sont courts
            self.all.append(text)
            if self.inside:
                self.main.append(text)


def extract(html):
    page = Paragraphs()
    page.feed(html)
    page.close_paragraph()
    return page.main or page.all


def sentences(lines):
    """La voix a besoin d'une ponctuation à la fin de chaque ligne."""
    found = (line.strip() for line in lines)
    return ' '.join(line if line[-1] in '.!?…:;,»"。！？' else f'{line}.' for line in found if line)


def article(link, title, summary):
    whole = extract(download(link)) if link else []
    # Une page qui en dit moins que le flux n'est pas l'article
    if len(' '.join(whole)) < len(' '.join(summary)) + 200:
        whole = summary
    return sentences([title, *whole])[:MAX_SPOKEN]


def say(request):
    head, _, body = request.partition('\n')
    if head == 'article':
        link, title, *summary = body.split('\n') + ['']
        return article(link.strip(), title, summary) or None
    if head == 'headlines':
        words = lang.of(__name__)
        lines = [line[2:] if line.startswith('- ') else line for line in body.splitlines()]
        return sentences([words.HEADLINES, *lines])[:MAX_SPOKEN] if any(lines) else words.NOTHING


def handle(question, state):
    words = lang.of(__name__)
    if words.READ.search(question.replace('’', "'")):
        return Result(words.GOING, 'joie', order='app=News;read')
