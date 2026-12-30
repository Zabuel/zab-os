// Bloc-notes : des fichiers texte UTF-8 dans /zab/notepad. La police est a
// chasse fixe et sans accents : ils sont dessines par-dessus la lettre.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <algorithm>
#include <string>
#include <vector>

#include "apps.h"
#include "browser.h"
#include "player.h"
#include "safepath.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr int COLS = 29, ROWS = 6, CELL_W = 8, CELL_H = 16, LEFT = 4, TOP = 21;
constexpr size_t MAX_BYTES = 12000;  // au-dela, la memoire ne suit plus
constexpr uint32_t AUTOSAVE_MS = 8000;
constexpr size_t MAX_NAME = 24;
constexpr int LIST_VISIBLE = 5, LIST_ROW = 18;

enum class Next { Back, Menu };

String notePath(const String& name) { return String(ZAB_NOTEPAD) + "/" + name + ".txt"; }

// ---------------------------------------------------------------- messages

// Vrai pour Entree, faux pour Del ou Esc
bool ask(const String& question, const String& detail, const char* footer) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        lcd.setTextColor(color());
        lcd.drawString(tr("NOTEPAD"), 8, 2);
        lcd.drawFastHLine(0, 20, 240, color());
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(tr(question.c_str()), 120, 50);
        lcd.setTextColor(color());
        lcd.drawCentreString(tr(detail.c_str()), 120, 74);
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr(footer), 8, 119);
    });
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) return true;
        if (keys.del || keys.esc) return false;
        delay(10);
    }
}

void message(const String& text, const String& detail = "") { ask(text, detail, N_("Enter : OK")); }

// Nom d'une note ; vide si abandon (Esc)
String askName(const String& title, String name) {
    String warning;
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                lcd.fillScreen(BLACK);
                lcd.setTextColor(color());
                lcd.drawString(tr(title.c_str()), 8, 2);
                lcd.drawFastHLine(0, 20, 240, color());
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Note name"), 12, 34);
                lcd.drawRoundRect(8, 54, 224, 24, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(name + "_", 14, 58);
                lcd.setTextColor(color());
                lcd.drawString(tr(warning.c_str()), 12, 88);
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Enter : OK   Esc : cancel"), 8, 119);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return "";
        if (keys.del && name.length()) {
            name.remove(name.length() - 1);
            warning = "";
            redraw = true;
        }
        for (char c : keys.word) {
            if (name.length() < MAX_NAME) name += c;
            warning = "";
            redraw = true;
        }
        if (keys.enter) {
            String wanted = name;
            wanted.trim();
            if (!SafePath::validName(std::string(wanted.c_str()) + ".txt") || wanted.startsWith(".")) {
                warning = N_("Name not allowed");
            } else if (SD.exists(notePath(wanted))) {
                warning = N_("This name already exists");
            } else {
                return wanted;
            }
            redraw = true;
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- fichier

struct Note {
    String name;
    std::u32string text;
    bool crlf = false, bom = false;  // gardes tels quels a l'enregistrement
};

// Octets invalides : pris comme du Latin-1 (vieux fichiers Windows)
std::u32string decode(const std::string& bytes) {
    std::u32string out;
    out.reserve(bytes.size());
    for (size_t i = 0; i < bytes.size();) {
        const uint8_t first = bytes[i];
        int extra = first >= 0xF0 && first < 0xF8 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
        uint32_t code = extra ? first & (0x3F >> extra) : first;
        bool valid = i + extra < bytes.size();
        for (int k = 1; valid && k <= extra; k++) {
            const uint8_t next = bytes[i + k];
            valid = (next & 0xC0) == 0x80;
            code = (code << 6) | (next & 0x3F);
        }
        if (!valid) {
            code = first;
            extra = 0;
        }
        out += char32_t(code);
        i += extra + 1;
    }
    return out;
}

std::string encode(uint32_t c) {
    std::string out;
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xF0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 0x3F));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    }
    return out;
}

bool load(Note& note) {
    File file = SD.open(notePath(note.name), FILE_READ);
    if (!file) {
        message(N_("Cannot read this note"));
        return false;
    }
    if (file.size() > MAX_BYTES) {
        file.close();
        message(N_("Note too long"), N_("Edit it on the PC"));
        return false;
    }
    std::string bytes(file.size(), '\0');
    const bool complete = bytes.empty() ||
                          file.read(reinterpret_cast<uint8_t*>(&bytes[0]), bytes.size()) == int(bytes.size());
    file.close();
    if (!complete) {
        message(N_("Cannot read this note"));
        return false;
    }
    note.text = decode(bytes);
    note.bom = !note.text.empty() && note.text[0] == 0xFEFF;
    if (note.bom) note.text.erase(0, 1);
    note.crlf = note.text.find(U"\r\n") != std::u32string::npos;
    if (note.crlf) note.text.erase(std::remove(note.text.begin(), note.text.end(), U'\r'), note.text.end());
    return true;
}

// Ecrit a cote puis remplace : une coupure ne perd pas l'ancienne version
bool save(const Note& note) {
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_NOTEPAD);
    const String path = notePath(note.name), temp = path + ".tmp";
    File file = SD.open(temp, FILE_WRITE);
    if (!file) return false;
    std::string bytes = note.bom ? encode(0xFEFF) : std::string();
    for (char32_t c : note.text) {
        if (c == U'\n' && note.crlf) bytes += '\r';
        bytes += encode(c);
    }
    const bool written = file.write(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) == bytes.size();
    file.close();
    if (!written) {
        SD.remove(temp);
        return false;
    }
    SD.remove(path);
    return SD.rename(temp, path);
}

// ---------------------------------------------------------------- affichage

struct Line {
    size_t start, length;  // sans le retour a la ligne
};

// Coupe aux espaces quand c'est possible
std::vector<Line> wrap(const std::u32string& text) {
    std::vector<Line> lines;
    size_t start = 0;
    while (true) {
        size_t end = start;
        while (end < text.size() && text[end] != U'\n' && end - start < COLS) end++;
        if (end < text.size() && text[end] == U'\n') {
            lines.push_back({start, end - start});
            start = end + 1;
        } else if (end >= text.size() && end - start < COLS) {
            lines.push_back({start, end - start});
            return lines;
        } else {
            size_t cut = end;
            while (cut > start && text[cut - 1] != U' ') cut--;
            if (cut == start) cut = end;  // mot plus long que la ligne
            lines.push_back({start, cut - start});
            start = cut;
        }
    }
}

int lineOf(const std::vector<Line>& lines, size_t cursor) {
    int line = 0;
    while (line + 1 < int(lines.size()) && lines[line + 1].start <= cursor) line++;
    return line;
}

enum class Mark { None, Acute, Grave, Hat, Dots, Cedilla };

void drawChar(lgfx::LovyanGFX& g, char32_t c, int x, int y, uint16_t ink) {
    struct Accented {
        char32_t code;
        char base;
        Mark mark;
    };
    static const Accented TABLE[] = {
        {U'é', 'e', Mark::Acute}, {U'è', 'e', Mark::Grave}, {U'ê', 'e', Mark::Hat},
        {U'ë', 'e', Mark::Dots},  {U'à', 'a', Mark::Grave}, {U'â', 'a', Mark::Hat},
        {U'î', 'i', Mark::Hat},   {U'ï', 'i', Mark::Dots},  {U'ô', 'o', Mark::Hat},
        {U'ö', 'o', Mark::Dots},  {U'ù', 'u', Mark::Grave}, {U'û', 'u', Mark::Hat},
        {U'ü', 'u', Mark::Dots},  {U'ç', 'c', Mark::Cedilla}, {U'É', 'E', Mark::Acute},
        {U'È', 'E', Mark::Grave}, {U'À', 'A', Mark::Grave}, {U'Ç', 'C', Mark::Cedilla},
    };
    char base = c >= 32 && c < 127 ? char(c) : '?';
    Mark mark = Mark::None;
    for (const Accented& a : TABLE) {
        if (a.code == c) {
            base = a.base;
            mark = a.mark;
        }
    }
    g.drawChar(base, x, y);
    // Les majuscules montent plus haut : l'accent se place au-dessus
    const int top = y + (base >= 'a' ? 2 : 0);
    switch (mark) {
        case Mark::Acute: g.drawLine(x + 3, top + 2, x + 5, top, ink); break;
        case Mark::Grave: g.drawLine(x + 2, top, x + 4, top + 2, ink); break;
        case Mark::Hat:
            g.drawLine(x + 1, top + 2, x + 3, top, ink);
            g.drawLine(x + 3, top, x + 5, top + 2, ink);
            break;
        case Mark::Dots:
            if (base == 'i') g.fillRect(x, top, 8, 3, BLACK);  // a la place du point
            g.fillRect(x + 1, top + 1, 2, 2, ink);
            g.fillRect(x + 5, top + 1, 2, 2, ink);
            break;
        case Mark::Cedilla:
            g.drawFastVLine(x + 3, y + 13, 2, ink);
            g.drawFastHLine(x + 2, y + 15, 2, ink);
            break;
        default: break;
    }
}

void drawEditor(const Note& note, const std::vector<Line>& lines, size_t cursor, int first,
                bool modified) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& g = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        g.fillScreen(BLACK);
        g.setTextColor(color());
        g.drawString(plainText(note.name) + (modified ? " *" : ""), 8 + ox, 2 + oy);
        drawWifiIcon();
        g.drawFastHLine(ox, 18 + oy, 240, color());

        g.setFont(&fonts::AsciiFont8x16);
        const int current = lineOf(lines, cursor);
        for (int row = 0; row < ROWS && first + row < int(lines.size()); row++) {
            const Line& line = lines[first + row];
            const int y = TOP + row * CELL_H + oy;
            g.setTextColor(WHITE);
            for (size_t i = 0; i < line.length; i++) {
                drawChar(g, note.text[line.start + i], LEFT + i * CELL_W + ox, y, WHITE);
            }
            if (first + row == current) {
                const int x = LEFT + (cursor - line.start) * CELL_W + ox;
                g.fillRect(x, y, 2, CELL_H, color());
            }
        }
        g.setFont(&Fonts::small);
        g.setTextColor(DARKGREY);
        g.drawString(String(tr("Line")) + " " + String(current + 1) + "/" + String(lines.size()), 8 + ox, 119 + oy);
        g.drawRightString(tr("Fn + H : Help"), 232 + ox, 119 + oy);
    });
}

void drawEditorHelp() {
    static const char* const LINES[] = {
        "Type to write",
        "Del : Erase",
        "Fn + ; . , / : Move cursor",
        "Fn + e r a c u : French accents",
        "Fn + Del : Erase forward",
        "Fn + H : Close this help",
        "Esc : Save, back to the list",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

// ---------------------------------------------------------------- editeur

// Code de la touche d'edition maintenue (effacement ou fleche), 0 sinon
uint8_t heldKey(bool& fn) {
    auto& keyboard = M5Cardputer.Keyboard;
    fn = keyboard.keysState().fn;
    for (const Point2D_t& position : keyboard.keyList()) {
        const uint8_t code = keyboard.getKeyValue(position).value_first;
        if (code == KEY_BACKSPACE) return code;
        if (fn && (code == ';' || code == '.' || code == ',' || code == '/')) return code;
    }
    return 0;
}

void edit(Note& note) {
    size_t cursor = note.text.size();
    std::vector<Line> lines = wrap(note.text);
    int first = 0, column = -1;  // colonne gardee en montant et descendant
    bool modified = false, help = false, redraw = true;
    uint32_t changed = 0, repeatAt = 0;
    uint8_t repeated = 0;

    auto insert = [&](char32_t c) {
        if (note.text.size() >= MAX_BYTES / 2) return;  // 2 octets au pire
        note.text.insert(cursor++, 1, c);
        modified = true;
        column = -1;
    };
    auto erase = [&](bool forward) {
        if (forward ? cursor >= note.text.size() : cursor == 0) return;
        if (!forward) cursor--;
        note.text.erase(cursor, 1);
        modified = true;
        column = -1;
    };
    auto move = [&](uint8_t arrow) {
        if (arrow == ',' && cursor) cursor--;
        if (arrow == '/' && cursor < note.text.size()) cursor++;
        if (arrow == ',' || arrow == '/') {
            column = -1;
            return;
        }
        const int line = lineOf(lines, cursor);
        const int target = line + (arrow == ';' ? -1 : 1);
        if (target < 0 || target >= int(lines.size())) return;
        if (column < 0) column = cursor - lines[line].start;
        // Une ligne coupee finit avant la position qui ouvre la suivante
        size_t last = lines[target].length;
        if (target + 1 < int(lines.size()) && lines[target + 1].start == lines[target].start + last && last) last--;
        cursor = lines[target].start + min(size_t(column), last);
    };
    auto store = [&]() {
        if (!modified) return true;
        if (!save(note)) return false;
        modified = false;
        return true;
    };
    // Quitter sans pouvoir enregistrer ne se fait que sur confirmation
    auto canLeave = [&]() {
        return store() || ask(N_("Cannot save the note"), N_("Leave and lose changes ?"), N_("Enter : leave   Del : stay"));
    };

    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool fn = false;
        const uint8_t held = heldKey(fn);
        const bool typed = keys.enter || keys.del || keys.tab || !keys.word.empty();

        if (keys.esc) {
            if (canLeave()) return;
            redraw = true;
        } else if (help) {
            for (char c : keys.word) scrollHelp(c);
            bool close = keys.del;
            for (char c : keys.word) close = close || c == 'h' || c == 'H';
            if (close) {
                help = false;
                redraw = true;
            }
        } else if (typed) {
            if (keys.enter) insert(U'\n');
            if (keys.tab) {
                insert(U' ');
                insert(U' ');
            }
            if (keys.del) erase(fn);
            for (char c : keys.word) {
                if (!fn) {
                    insert(c);
                } else if (c == 'h' || c == 'H') {
                    help = true;
                    drawEditorHelp();
                } else if (c == ';' || c == '.' || c == ',' || c == '/') {
                    move(c);
                } else if (c == '`') {
                    insert(U'`');
                } else {
                    const char32_t accent = c == 'e' ? U'é' : c == 'r' ? U'è' : c == 'a' ? U'à'
                                            : c == 'c' ? U'ç' : c == 'u' ? U'ù' : 0;
                    if (accent) insert(accent);
                }
                lines = wrap(note.text);
            }
            lines = wrap(note.text);
            changed = millis();
            redraw = true;
        }

        // Repetition de l'effacement et des fleches maintenus
        if (help || held != repeated) {
            repeated = held;
            repeatAt = millis() + 450;
        } else if (held && millis() >= repeatAt) {
            if (held == KEY_BACKSPACE) erase(fn);
            else move(held);
            lines = wrap(note.text);
            repeatAt = millis() + 70;
            changed = millis();
            redraw = true;
        }

        if (modified && millis() - changed > AUTOSAVE_MS) {
            if (store()) redraw = true;
            changed = millis();
        }
        if (redraw && !help) {
            redraw = false;
            const int line = lineOf(lines, cursor);
            first = max(0, max(min(first, line), line - ROWS + 1));
            drawEditor(note, lines, cursor, first, modified);
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- liste

int drawListHelp(int first) {
    static const char* const LINES[] = {
        "N : New note",
        "Enter : Open",
        "R : Rename",
        "D : Delete",
        "Up / Down : Select",
        "Del : Back",
        "Esc : Return to menu",
        "Notes : /zab/notepad",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

Next help() {
    int line = drawListHelp(0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return Next::Menu;
        if (keys.del) return Next::Back;
        for (char c : keys.word) {
            if (c == 'h' || c == 'H') return Next::Back;
            if (c == ';') line = drawListHelp(line - 1);
            if (c == '.') line = drawListHelp(line + 1);
        }
        delay(10);
    }
}

void drawList(const std::vector<String>& files, int selected, int first) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int count = files.size();
        lcd.fillScreen(BLACK);
        lcd.setTextColor(color());
        lcd.drawString(String(tr("NOTEPAD")) + "  " + String(count ? selected + 1 : 0) + "/" + String(count), 8, 2);
        drawWifiIcon();
        lcd.drawFastHLine(0, 20, 240, color());
        if (!count) {
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString(tr("No note yet"), 120, 60);
        }
        for (int row = 0; row < LIST_VISIBLE && first + row < count; row++) {
            const int index = first + row;
            const int y = 24 + row * LIST_ROW;
            if (index == selected) lcd.fillRect(4, y, 232, 17, color());
            lcd.setTextColor(index == selected ? BLACK : WHITE);
            lcd.drawString(plainText(files[index].substring(0, files[index].length() - 4)), 10, y + 1);
        }
        drawFooter("N : New");
    });
}

void loopUi() {
    int selected = 0, first = 0;
    String wanted;  // note a selectionner au prochain affichage
    while (true) {
        const std::vector<String> files = listFiles(ZAB_NOTEPAD, ".txt");
        const int count = files.size();
        for (int i = 0; i < count; i++) {
            if (files[i] == wanted + ".txt") selected = i;
        }
        wanted = "";
        selected = max(0, min(selected, count - 1));
        first = max(0, max(min(first, selected), selected - LIST_VISIBLE + 1));
        drawList(files, selected, first);

        bool redraw = false;
        while (!redraw) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.esc || keys.del) return;
            Note note;
            if (count) note.name = files[selected].substring(0, files[selected].length() - 4);
            bool open = keys.enter && count;
            for (char c : keys.word) {
                if (c == 'h' || c == 'H') {
                    if (help() == Next::Menu) return;
                    redraw = true;
                } else if (c == 'n' || c == 'N') {
                    const String name = askName(N_("NEW NOTE"), "");
                    if (name.length()) {
                        note.name = name;
                        if (save(note)) open = true;
                        else message(N_("Cannot write on the card"));
                    }
                    redraw = true;
                } else if (!count) {
                    continue;
                } else if (c == ';') {
                    selected = (selected + count - 1) % count;
                    redraw = true;
                } else if (c == '.') {
                    selected = (selected + 1) % count;
                    redraw = true;
                } else if (c == 'r' || c == 'R') {
                    const String name = askName(N_("RENAME"), note.name);
                    if (name.length()) {
                        if (SD.rename(notePath(note.name), notePath(name))) wanted = name;
                        else message(N_("Cannot rename the note"));
                    }
                    redraw = true;
                } else if (c == 'd' || c == 'D') {
                    if (ask(N_("Delete this note ?"), plainText(note.name), N_("Enter : yes   Del : no")) &&
                        !SD.remove(notePath(note.name))) {
                        message(N_("Cannot delete the note"));
                    }
                    redraw = true;
                }
                break;
            }
            if (open) {
                if (load(note)) edit(note);
                wanted = note.name;
                redraw = true;
            }
            delay(10);
        }
    }
}

}  // namespace

void runNotepad() {
    openApp();
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    loopUi();
}
