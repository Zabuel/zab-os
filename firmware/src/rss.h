// Lecture d'un flux RSS 2.0, RDF ou Atom, octet par octet : le fichier n'est jamais entier en memoire
// (pas de PSRAM). Aucune dependance Arduino : il s'essaie aussi sur le PC.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <functional>
#include <string>

namespace Rss {

struct Item {
    std::string title, link, body;  // UTF-8, sans balises ; body : un '\n' par paragraphe
    int64_t date = 0;               // secondes depuis 1970 en temps universel, 0 si inconnue
};

// ---------------------------------------------------------------- caracteres

inline void appendUtf8(std::string& out, uint32_t c) {
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | c >> 6);
        out += char(0x80 | (c & 63));
    } else if (c < 0x10000) {
        out += char(0xE0 | c >> 12);
        out += char(0x80 | (c >> 6 & 63));
        out += char(0x80 | (c & 63));
    } else {
        out += char(0xF0 | c >> 18);
        out += char(0x80 | (c >> 12 & 63));
        out += char(0x80 | (c >> 6 & 63));
        out += char(0x80 | (c & 63));
    }
}

// Les signes typographiques et les lettres que la police de l'ecran n'a pas, remplaces par leur proche
inline void appendShown(std::string& out, uint32_t c) {
    // Les lettres Latin-1 que la police n'a pas ; les autres (é, à, ç, ñ, ü, ß...) passent telles quelles
    const char* plain = nullptr;
    switch (c) {
        case 0x2018: case 0x2019: case 0x201A: case 0x2032: plain = "'"; break;
        case 0x201C: case 0x201D: case 0x201E: case 0x00AB: case 0x00BB: plain = "\""; break;
        case 0x2026: plain = "..."; break;
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2212: case 0x2022: case 0x00B7:
            plain = "-"; break;
        case 0x00A0: case 0x2009: case 0x200A: case 0x202F: case 0x2002: case 0x2003: plain = " "; break;
        case 0x00AD: case 0x200B: case 0x200C: case 0x200D: case 0xFEFF: plain = ""; break;
        case 0x0152: plain = "Oe"; break;
        case 0x0153: plain = "oe"; break;
        case 0x20AC: plain = "EUR"; break;
        case 0xC3: case 0xC5: plain = "A"; break;
        case 0xC6: plain = "AE"; break;
        case 0xCC: plain = "I"; break;
        case 0xD0: plain = "D"; break;
        case 0xD2: case 0xD5: case 0xD8: plain = "O"; break;
        case 0xD7: plain = "x"; break;
        case 0xDD: plain = "Y"; break;
        case 0xDE: plain = "Th"; break;
        case 0xE3: case 0xE5: plain = "a"; break;
        case 0xE6: plain = "ae"; break;
        case 0xEC: plain = "i"; break;
        case 0xF0: plain = "d"; break;
        case 0xF2: case 0xF5: case 0xF8: plain = "o"; break;
        case 0xF7: plain = "/"; break;
        case 0xFD: case 0xFF: plain = "y"; break;
        case 0xFE: plain = "th"; break;
    }
    if (plain) {
        out += plain;
        return;
    }
    appendUtf8(out, c);
}

// « &amp; », « &#8217; », « &eacute; »... : renvoie 0 si ce n'est pas une entite connue
inline uint32_t entity(const std::string& name) {
    if (name.size() > 1 && name[0] == '#') {
        const bool hex = name[1] == 'x' || name[1] == 'X';
        const long value = strtol(name.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10);
        return value > 0 && value < 0x110000 ? uint32_t(value) : 0;
    }
    static const struct {
        const char* name;
        uint32_t code;
    } NAMED[] = {
        {"amp", '&'},      {"lt", '<'},       {"gt", '>'},       {"quot", '"'},     {"apos", '\''},    {"nbsp", ' '},
        {"rsquo", 0x2019}, {"lsquo", 0x2018}, {"rdquo", 0x201D}, {"ldquo", 0x201C}, {"laquo", 0xAB},   {"raquo", 0xBB},
        {"hellip", 0x2026},{"ndash", 0x2013}, {"mdash", 0x2014}, {"euro", 0x20AC},  {"oelig", 0x153},  {"deg", 0xB0},
        {"agrave", 0xE0},  {"aacute", 0xE1},  {"acirc", 0xE2},   {"auml", 0xE4},    {"ccedil", 0xE7},  {"egrave", 0xE8},
        {"eacute", 0xE9},  {"ecirc", 0xEA},   {"euml", 0xEB},    {"iacute", 0xED},  {"icirc", 0xEE},   {"iuml", 0xEF},
        {"ntilde", 0xF1},  {"oacute", 0xF3},  {"ocirc", 0xF4},   {"ouml", 0xF6},    {"ugrave", 0xF9},  {"uacute", 0xFA},
        {"ucirc", 0xFB},   {"uuml", 0xFC},    {"szlig", 0xDF},   {"Agrave", 0xC0},  {"Eacute", 0xC9},  {"Ccedil", 0xC7},
        {"iexcl", 0xA1},   {"iquest", 0xBF},
    };
    for (const auto& one : NAMED) {
        if (name == one.name) return one.code;
    }
    return 0;
}

// Du HTML au texte : balises retirees, entites decodees, blancs reunis. Au plus "limit" octets
inline std::string htmlToText(const std::string& html, size_t limit) {
    std::string out;
    bool space = false, line = false;
    const size_t size = html.size();
    for (size_t i = 0; i < size && out.size() < limit; i++) {
        const unsigned char c = html[i];
        if (c == '<' && i + 1 < size && (isalpha((unsigned char)html[i + 1]) || html[i + 1] == '/' || html[i + 1] == '!')) {
            const size_t end = html.find('>', i);
            if (end == std::string::npos) break;  // balise coupee par la limite
            size_t from = i + 1 + (html[i + 1] == '/');
            std::string name;
            while (from < end && isalnum((unsigned char)html[from])) name += char(tolower((unsigned char)html[from++]));
            // Le contenu d'un script ou d'un style n'est pas du texte
            if ((name == "script" || name == "style") && html[i + 1] != '/') {
                const size_t close = html.find("</" + name, end);
                i = close == std::string::npos ? size : html.find('>', close);
                if (i == std::string::npos) break;
                continue;
            }
            if (name == "p" || name == "br" || name == "div" || name == "li" || name == "tr" ||
                (name.size() == 2 && name[0] == 'h')) line = true;
            i = end;
            continue;
        }
        uint32_t code = c;
        if (c == '&') {
            const size_t end = html.find(';', i + 1);
            if (end != std::string::npos && end - i <= 10) {
                const uint32_t found = entity(html.substr(i + 1, end - i - 1));
                if (found) {
                    code = found;
                    i = end;
                }
            }
        } else if (c >= 0xC0) {  // suite d'octets UTF-8 : un seul caractere
            const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            code = c & (0x3F >> more);
            for (int k = 0; k < more && i + 1 < size && (html[i + 1] & 0xC0) == 0x80; k++) {
                code = code << 6 | (html[++i] & 0x3F);
            }
        }
        if (code == ' ' || code == '\t' || code == '\r' || code == '\n' || code == 0xA0 || code < 32) {
            space = true;
            continue;
        }
        if (!out.empty() && line) out += '\n';
        else if (!out.empty() && space) out += ' ';
        space = line = false;
        appendShown(out, code);
    }
    return out;
}

// ---------------------------------------------------------------- dates

// Jours depuis le 1er janvier 1970 (algorithme de Howard Hinnant)
inline int64_t days(int year, int month, int day) {
    year -= month <= 2;
    const int era = year / 400;
    const int of = year - era * 400;
    const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return int64_t(era) * 146097 + of * 365 + of / 4 - of / 100 + doy - 719468;
}

// « +0200 », « -05:00 », « GMT », « Z », « EST »... en secondes
inline long zoneOffset(const char* text) {
    while (*text == ' ') text++;
    if (*text == '+' || *text == '-') {
        const int sign = *text++ == '-' ? -1 : 1;
        int digits = 0, value = 0;
        for (; (isdigit((unsigned char)*text) || *text == ':') && digits < 4; text++) {
            if (*text == ':') continue;
            value = value * 10 + *text - '0';
            digits++;
        }
        if (digits <= 2) value *= 100;
        return sign * (value / 100 * 3600L + value % 100 * 60L);
    }
    static const struct {
        const char* name;
        int hours;
    } NAMED[] = {{"EST", -5}, {"EDT", -4}, {"CST", -6}, {"CDT", -5}, {"PST", -8}, {"PDT", -7}, {"CET", 1}, {"CEST", 2}};
    for (const auto& one : NAMED) {
        if (!strncmp(text, one.name, strlen(one.name))) return one.hours * 3600L;
    }
    return 0;  // GMT, UT, Z ou rien
}

// « Tue, 10 Jun 2003 04:00:00 +0200 » (RSS) ou « 2003-12-13T18:30:02+01:00 » (Atom), 0 si illisible
inline int64_t parseDate(const std::string& text) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0, used = 0;
    const char* at = text.c_str();
    while (*at == ' ') at++;
    if (sscanf(at, "%4d-%2d-%2d%n", &year, &month, &day, &used) == 3 && used >= 8) {
        at += used;
        if ((*at == 'T' || *at == ' ') && sscanf(at + 1, "%2d:%2d%n", &hour, &minute, &used) == 2) {
            at += 1 + used;
            if (sscanf(at, ":%2d%n", &second, &used) == 1) at += used;
            if (*at == '.') {
                at++;
                while (isdigit((unsigned char)*at)) at++;
            }
        }
    } else {
        const char* comma = strchr(at, ',');
        if (comma) at = comma + 1;
        char name[4] = {};
        if (sscanf(at, " %d %3s %d %d:%d%n", &day, name, &year, &hour, &minute, &used) < 5) {
            if (sscanf(at, " %d %3s %d%n", &day, name, &year, &used) < 3) return 0;
            hour = minute = 0;
        }
        at += used;
        if (sscanf(at, ":%2d%n", &second, &used) == 1) at += used;
        static const char* const MONTHS = "JanFebMarAprMayJunJulAugSepOctNovDec";
        const char* found = strlen(name) == 3 ? strstr(MONTHS, name) : nullptr;
        if (!found) return 0;
        month = int(found - MONTHS) / 3 + 1;
        if (year < 100) year += 2000;
    }
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31) return 0;
    return days(year, month, day) * 86400 + hour * 3600 + minute * 60 + second - zoneOffset(at);
}

// ---------------------------------------------------------------- analyse

class Parser {
public:
    static constexpr size_t RAW_MAX = 12000;   // HTML d'un article garde avant nettoyage
    static constexpr size_t TITLE_BYTES = 200, URL_BYTES = 300, BODY_BYTES = 4000;

    std::string feedTitle;
    int items = 0;

    // "onItem" renvoie false pour arreter la lecture
    explicit Parser(std::function<bool(Item&)> onItem) : onItem(onItem) {}

    bool done() const { return stopped; }

    void feed(const char* data, size_t count) {
        for (size_t i = 0; i < count && !stopped; i++) byte((unsigned char)data[i]);
    }

private:
    enum State { TEXT, TAG, COMMENT, CDATA };
    enum Field { NONE, TITLE, LINK, DATE, SUMMARY, CONTENT, FEED_TITLE };

    std::function<bool(Item&)> onItem;
    State state = TEXT;
    Field field = NONE;
    std::string tag, raw, amp, fieldTag;
    Item item;
    std::string summary, content, guid;
    bool latin = false, inItem = false, inImage = false, stopped = false, inAmp = false;
    char quote = 0;

    // ISO-8859-1 et Windows-1252 passent en UTF-8 des l'entree
    void byte(unsigned char c) {
        if (latin && c >= 0x80) {
            static const uint16_t CP1252[32] = {0x20AC, 0x81,   0x201A, 0x192,  0x201E, 0x2026, 0x2020, 0x2021,
                                                0x2C6,  0x2030, 0x160,  0x2039, 0x152,  0x8D,   0x17D,  0x8F,
                                                0x90,   0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
                                                0x2DC,  0x2122, 0x161,  0x203A, 0x153,  0x9D,   0x17E,  0x178};
            std::string utf;
            appendUtf8(utf, c < 0xA0 ? CP1252[c - 0x80] : c);
            for (char one : utf) step(one);
        } else {
            step(char(c));
        }
    }

    void keep(char c) {
        if (field != NONE && raw.size() < RAW_MAX) raw += c;
    }

    void endAmp(bool closed) {
        // Les entites du XML sont decodees ici ; celles du HTML (&eacute;) le seront avec le texte
        const uint32_t code = closed ? entity(amp) : 0;
        if (code && code < 128) {
            keep(char(code));
        } else {
            keep('&');
            for (char c : amp) keep(c);
            if (closed) keep(';');
        }
        inAmp = false;
    }

    void step(char c) {
        switch (state) {
            case TEXT:
                if (inAmp) {
                    if (c == ';') return endAmp(true);
                    if (c != '<' && c != '&' && c != ' ' && amp.size() < 10) {
                        amp += c;
                        return;
                    }
                    endAmp(false);
                }
                if (c == '<') {
                    state = TAG;
                    tag.clear();
                    quote = 0;
                } else if (c == '&') {
                    inAmp = true;
                    amp.clear();
                } else {
                    keep(c);
                }
                break;
            case TAG:
                if (quote) {
                    if (c == quote) quote = 0;
                } else if (c == '>') {
                    state = TEXT;
                    element();
                    break;
                } else if ((c == '"' || c == '\'') && !tag.empty() && tag[0] != '!') {
                    quote = c;
                }
                if (tag.size() < 600) tag += c;
                if (tag == "!--") {
                    state = COMMENT;
                    tag.clear();
                } else if (tag == "![CDATA[") {
                    state = CDATA;
                    tag.clear();
                }
                break;
            case COMMENT:  // "tag" garde les deux derniers caracteres
                if (c == '>' && tag == "--") state = TEXT;
                tag += c;
                if (tag.size() > 2) tag.erase(0, tag.size() - 2);
                break;
            case CDATA:  // tel quel jusqu'a « ]]> »
                if (c == '>' && tag == "]]") {
                    state = TEXT;
                    break;
                }
                tag += c;
                if (tag.size() > 2) {
                    keep(tag[0]);
                    tag.erase(0, 1);
                }
                break;
        }
    }

    std::string attribute(const char* name) const {
        const std::string wanted = std::string(" ") + name + "=";
        size_t at = tag.find(wanted);
        if (at == std::string::npos) return "";
        at += wanted.size();
        if (at >= tag.size() || (tag[at] != '"' && tag[at] != '\'')) return "";
        const size_t end = tag.find(tag[at], at + 1);
        return end == std::string::npos ? "" : tag.substr(at + 1, end - at - 1);
    }

    void element() {
        if (tag.empty()) return;
        if (tag[0] == '?') {  // <?xml encoding="..."?>
            std::string low;
            for (char c : tag) low += char(tolower((unsigned char)c));
            if (low.find("iso-8859-1") != std::string::npos || low.find("iso-8859-15") != std::string::npos ||
                low.find("windows-1252") != std::string::npos) latin = true;
            return;
        }
        if (tag[0] == '!') return;
        const bool closing = tag[0] == '/';
        const bool empty = tag.back() == '/';
        std::string name;
        for (size_t i = closing; i < tag.size() && !isspace((unsigned char)tag[i]) && tag[i] != '/'; i++) name += tag[i];

        if (field != NONE) {
            if (closing && name == fieldTag) return endField();
            // Balises a l'interieur d'un champ (Atom « xhtml ») : gardees pour les paragraphes
            keep('<');
            for (char c : tag) keep(c);
            keep('>');
            return;
        }
        if (name == "item" || name == "entry") {
            if (closing) return endItem();
            inItem = true;
            item = Item();
            summary.clear();
            content.clear();
            guid.clear();
            return;
        }
        if (name == "image" || name == "textinput") inImage = !closing && !empty;
        if (closing) return;
        Field wanted = NONE;
        if (inItem) {
            if (name == "title") wanted = TITLE;
            else if (name == "pubDate" || name == "dc:date" || name == "published" || name == "issued") wanted = DATE;
            else if ((name == "updated" || name == "modified") && !item.date) wanted = DATE;
            else if (name == "description" || name == "summary") wanted = SUMMARY;
            else if (name == "content:encoded" || name == "content") wanted = CONTENT;
            else if (name == "link") {
                // Atom : l'adresse est un attribut, et "self" ou "enclosure" ne menent pas a l'article
                const std::string href = attribute("href"), rel = attribute("rel");
                if (!href.empty()) {
                    if (rel.empty() || rel == "alternate") item.link = htmlToText(href, URL_BYTES);
                    return;
                }
                wanted = LINK;
            } else if (name == "guid") {
                wanted = LINK;
            }
        } else if (name == "title" && !inImage && feedTitle.empty()) {
            wanted = FEED_TITLE;
        }
        if (wanted == NONE || empty) return;
        field = wanted;
        fieldTag = name;
        raw.clear();
    }

    void endField() {
        const Field closed = field;
        field = NONE;
        switch (closed) {
            case TITLE: item.title = htmlToText(raw, TITLE_BYTES); break;
            case FEED_TITLE: feedTitle = htmlToText(raw, TITLE_BYTES); break;
            case LINK: (fieldTag == "guid" ? guid : item.link) = htmlToText(raw, URL_BYTES); break;
            case DATE: {
                const int64_t date = parseDate(raw);
                if (date) item.date = date;
                break;
            }
            case SUMMARY: summary = htmlToText(raw, BODY_BYTES); break;
            case CONTENT: content = htmlToText(raw, BODY_BYTES); break;
            default: break;
        }
        raw.clear();
    }

    void endItem() {
        if (!inItem) return;
        inItem = false;
        item.body = content.size() > summary.size() ? content : summary;
        if (item.link.empty() && guid.compare(0, 4, "http") == 0) item.link = guid;
        if (item.title.empty()) item.title = item.body.substr(0, 80);
        if (item.title.empty()) return;
        items++;
        if (!onItem(item)) stopped = true;
    }
};

}  // namespace Rss
