// Coffre : les identifiants venus de Bitwarden, chiffres sur la carte, tapes sur le PC par le Cardputer vu
// comme un clavier (USB ou Bluetooth).
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <WiFi.h>
#include <atomic>
#include <vector>

#include "apps.h"
#include "config.h"
#include "dates.h"
#include "fonts_latin.h"
#include "hidlink.h"
#include "i18n.h"
#include "keystrokes.h"
#include "player.h"
#include "screenshot.h"
#include "storage.h"
#include "usbport.h"
#include "vaultfile.h"
#include "widgets.h"

namespace {

using namespace Player;

const char* const PATH = ZAB_VAULT "/vault.zvault";
constexpr uint32_t LOCK_MS = 60000;  // sans touche, le coffre se referme
constexpr int ROWS = 4, ROW = 22, LIST_TOP = 47, MAX_PHRASE = 100;
constexpr uint16_t SOFT = DARKGREY, LINE = 0x3186;

enum class Next { Back, Lock, Menu };

bool ble = false, linked = false;  // "linked" : le clavier a ete ouvert, a refermer en sortant
uint32_t lastKey = 0;

// ---------------------------------------------------------------- l'ecran

String fit(String text, int width) {
    auto& lcd = M5Cardputer.Display;
    if (lcd.textWidth(text) <= width) return text;
    while (text.length() && lcd.textWidth(text + "...") > width) {
        int end = text.length() - 1;
        while (end > 0 && (text[end] & 0xC0) == 0x80) end--;
        text.remove(end);
    }
    return text + "...";
}

void header(const String& title, const String& right) {
    auto& lcd = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
    lcd.fillScreen(BLACK);
    lcd.setTextColor(color());
    lcd.drawString(title, 8 + x, 2 + y);
    lcd.setTextColor(SOFT);
    lcd.drawRightString(right, 184 + x, 2 + y);
    drawWifiIcon();
    lcd.drawFastHLine(x, 20 + y, 240, LINE);
}

// Les touches, avec le delai de verrouillage remis a zero a chaque appui
CardputerWifi::Keys readKeys() {
    const CardputerWifi::Keys keys = CardputerWifi::readKeys();
    if (keys.word.size() || keys.enter || keys.tab || keys.del || keys.esc) lastKey = millis();
    return keys;
}

bool idle() { return millis() - lastKey >= LOCK_MS; }

// Un ecran d'aide, jusqu'a Del ou Fn + Aa ; faux si Esc (retour au menu)
bool showHelp(const char* const* lines, int count) {
    int first = drawHelp(lines, count, 0);
    for (;;) {
        const CardputerWifi::Keys keys = readKeys();
        if (keys.esc) return false;
        if (keys.del || idle()) return true;
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) return true;
            if (c == ';') first = drawHelp(lines, count, first - 1);
            if (c == '.') first = drawHelp(lines, count, first + 1);
        }
        delay(10);
    }
}

bool help() {
    static const char* const LINES[] = {
        "Type : Search", "Up / Down : Choose", "Enter : Open / Type", "L : User name only", "P : Password only",
        "T : 2FA code", "Tab : Tab on the PC", "Del : Go back", "Fn + Opt : Options", "Locks after 1 minute", "File : /zab/vault", "Esc : Menu",
    };
    return showHelp(LINES, sizeof(LINES) / sizeof(LINES[0]));
}

bool french() { return Config::getString("kbdLayout", "FR") != "US"; }

// La disposition reglee sur le PC, partagee avec Keyboard
void options() {
    bool fr = french(), redraw = true;
    for (;;) {
        if (redraw) {
            redraw = false;
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
                header(tr("OPTIONS"), "");
                lcd.fillRoundRect(3 + x, 56 + y, 234, 20, 4, color());
                lcd.setTextColor(BLACK);
                lcd.drawCentreString(String("< ") + tr("PC layout") + " : " + (fr ? "FR" : "US") + " >", 120 + x, 58 + y);
            });
        }
        const CardputerWifi::Keys keys = readKeys();
        if (keys.del || keys.esc || keys.enter || idle()) break;
        for (char c : keys.word) {
            if (c == ',' || c == '/') fr = !fr, redraw = true;
        }
        delay(10);
    }
    Config::set("kbdLayout", fr ? "FR" : "US");
    CardputerWifi::clearEscape();
}

// ---------------------------------------------------------------- l'ouverture

void drawPhrase(const String& phrase, bool visible, const char* problem) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        header(tr("VAULT"), "");
        lcd.setTextColor(SOFT);
        lcd.drawCentreString(tr("Passphrase :"), 120 + x, 38 + y);
        lcd.drawRoundRect(4 + x, 62 + y, 232, 22, 4, color());
        if (visible) {  // la fin de la phrase, si elle depasse
            int from = 0;
            while (lcd.textWidth(phrase.c_str() + from) > 220) from++;
            lcd.setTextColor(WHITE);
            lcd.drawString(phrase.c_str() + from, 11 + x, 65 + y);
        } else {
            const int shown = min(int(phrase.length()), 24);
            for (int i = 0; i < shown; i++) lcd.fillCircle(14 + i * 9 + x, 73 + y, 3, WHITE);
        }
        if (problem) {
            lcd.setTextColor(color());
            lcd.drawCentreString(tr(problem), 120 + x, 100 + y);
        }
    });
}

// La cle est longue a calculer : elle part sur l'autre coeur pendant que « Ouverture... » ondule
Vault::State unlock(const String& phrase) {
    struct Job {
        const String* phrase;
        std::atomic<bool> done;
        Vault::State state;
    } job{&phrase, {false}, Vault::State::Damaged};
    const auto work = [](void* self) {
        Job& task = *static_cast<Job*>(self);
        task.state = Vault::open(PATH, *task.phrase);
        task.done = true;
        vTaskDelete(nullptr);
    };
    M5Cardputer.Display.fillScreen(BLACK);
    // Au rang de la tache de repos : elle doit garder la main de temps en temps, sans quoi le chien de garde
    // redemarre le Cardputer au bout de 5 secondes de calcul
    if (xTaskCreatePinnedToCore(work, "vault", 12288, &job, tskIDLE_PRIORITY, nullptr, 0) != pdPASS) return Vault::open(PATH, phrase);
    while (!job.done) {
        CardputerWifi::waveLine(tr("Opening..."), 55, color());
        delay(40);
    }
    return job.state;
}

// Faux si on renonce
bool askPhrase() {
    String phrase;
    phrase.reserve(MAX_PHRASE + 1);  // sans copies eparpillees en memoire
    const char* problem = nullptr;
    bool redraw = true, visible = false;  // masquee a chaque ouverture
    CardputerWifi::clearEscape();
    for (;;) {
        if (redraw) {
            redraw = false;
            drawPhrase(phrase, visible, problem);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc || (keys.del && !phrase.length())) return false;
        if (keys.del) {
            phrase.remove(phrase.length() - 1);
            redraw = true;
        }
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        for (char c : keys.word) {
            if (fn && (c == 'v' || c == 'V')) {
                visible = !visible;
                redraw = true;
            } else if (c == CardputerWifi::HELP_KEY) {
                static const char* const LINES[] = {"Type the passphrase", "Enter : Open", "Fn + V : Show / Hide",
                                                    "Del : Go back", "Esc : Menu"};
                lastKey = millis();
                if (!showHelp(LINES, sizeof(LINES) / sizeof(LINES[0]))) {
                    Vault::wipe(phrase);
                    return false;
                }
                redraw = true;
            } else if (c >= ' ' && c < 127 && phrase.length() < MAX_PHRASE) {
                phrase += c, redraw = true;
            }
        }
        if (keys.enter && phrase.length()) {
            const Vault::State state = unlock(phrase);
            Vault::wipe(phrase);
            CardputerWifi::clearEscape();
            if (state == Vault::State::Open) {
                lastKey = millis();
                return true;
            }
            problem = state == Vault::State::Missing ? N_("No vault on the card")
                      : state == Vault::State::WrongPassphrase ? N_("Wrong passphrase")
                      : state == Vault::State::TooBig ? N_("Vault too big")
                                                      : N_("Damaged vault");
            redraw = true;
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- la frappe

bool connected() { return ble ? BleLink::connected() : UsbLink::connected(); }

void report(uint8_t mods, uint8_t usage) {
    const uint8_t keys[6] = {usage};
    ble ? BleLink::send(mods, keys) : UsbLink::send(mods, keys);
    delay(ble ? 14 : 8);
}

void tap(uint8_t usage, uint8_t mods = 0) {
    report(mods, usage);
    report(0, 0);
}

// Les caracteres du clavier francais hors ASCII ; faux sinon
bool frenchKey(uint32_t code) {
    struct Key {
        uint16_t code;
        uint8_t usage, mods;
    };
    static const Key KEYS[] = {
        {0xE9, 0x1F, 0}, {0xE8, 0x24, 0}, {0xE7, 0x26, 0}, {0xE0, 0x27, 0}, {0xF9, 0x34, 0},  // é è ç à ù
        {0xA3, 0x30, Keys::SHIFT_MOD}, {0xB5, 0x31, Keys::SHIFT_MOD}, {0xA7, 0x38, Keys::SHIFT_MOD},  // £ µ §
        {0xB0, 0x2D, Keys::SHIFT_MOD}, {0x20AC, 0x08, Keys::ALTGR}, {0xA4, 0x30, Keys::ALTGR}, {0xB2, 0x35, 0},
    };
    for (const Key& key : KEYS) {
        if (key.code == code) {
            tap(key.usage, key.mods);
            return true;
        }
    }
    return false;
}

// Code Alt de Windows : Alt tenu, « 0 » puis le numero du caractere (page 1252) au pave numerique
void altCode(uint32_t code) {
    static const uint16_t HIGH_PAGE[32] = {0x20AC, 0, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160,
                                           0x2039, 0x152, 0, 0x17D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013,
                                           0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0, 0x17E, 0x178};
    int value = code >= 0xA0 && code <= 0xFF ? int(code) : code < 128 ? int(code) : 0;
    for (int i = 0; i < 32 && !value; i++) {
        if (HIGH_PAGE[i] == code) value = 0x80 + i;
    }
    if (!value) return;
    const int digits[] = {0, value / 100, value / 10 % 10, value % 10};
    report(Keys::ALT, 0);
    for (int d : digits) {
        report(Keys::ALT, d ? 0x58 + d : 0x62);
        report(Keys::ALT, 0);
    }
    report(0, 0);
}

void typeText(const String& text, bool fr) {
    for (size_t i = 0; i < text.length();) {
        const uint8_t first = text[i++];
        uint32_t code = first;
        if (first >= 0xC0) {  // UTF-8
            const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
            code = first & (0x3F >> more);
            for (int k = 0; k < more && i < text.length(); k++) code = code << 6 | (text[i++] & 0x3F);
        }
        if (code < 128) {
            const Keys::Stroke stroke = fr ? Keys::frStroke(code) : Keys::usStroke(code);
            if (!stroke.usage) continue;
            tap(stroke.usage, stroke.mods);
            if (stroke.dead) tap(0x2C);
            continue;
        }
        if (fr && frenchKey(code)) continue;
        // Accent circonflexe ou trema : la touche d'accent puis la voyelle
        static const uint16_t MARKED[] = {0xE2, 0xEA, 0xEE, 0xF4, 0xFB, 0xC2, 0xCA, 0xCE, 0xD4, 0xDB,
                                          0xE4, 0xEB, 0xEF, 0xF6, 0xFC, 0xFF, 0xC4, 0xCB, 0xCF, 0xD6, 0xDC};
        static const char BASE[] = "aeiouAEIOUaeiouyAEIOU";
        int at = -1;
        for (int k = 0; k < 21; k++) {
            if (MARKED[k] == code) at = k;
        }
        if (fr && at >= 0) {
            tap(0x2F, at < 10 ? 0 : Keys::SHIFT_MOD);
            const Keys::Stroke stroke = Keys::frStroke(BASE[at]);
            tap(stroke.usage, stroke.mods);
            continue;
        }
        // Le reste : code Alt, qui demande le verrouillage numerique
        const bool off = !ble && UsbLink::lights() >= 0 && !(UsbLink::lights() & 1);
        if (off) tap(0x53);
        altCode(code);
        if (off) tap(0x53);
    }
}

void note(const String& title, const char* text, int progress) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        header(title, ble ? "Bluetooth" : "USB");
        lcd.setTextColor(color());
        lcd.drawCentreString(tr(text), 120 + x, 55 + y);
        if (progress >= 0) {
            lcd.drawRoundRect(40 + x, 82 + y, 160, 9, 3, LINE);
            if (progress) lcd.fillRoundRect(40 + x, 82 + y, progress * 160 / 100, 9, 3, color());
        }
    });
}

// "what" : 0 identifiant puis mot de passe, 1 identifiant, 2 mot de passe, 3 code 2FA, 4 la touche Tab
void send(const String& title, const Vault::Entry& entry, int what) {
    // Le PC met un instant a reconnaitre le clavier qui vient d'apparaitre
    for (const uint32_t since = millis(); !connected() && millis() - since < 5000; delay(50)) {
        note(title, N_("Waiting..."), -1);
    }
    const char* problem = !connected() ? (ble ? N_("Pair \"ZAB Input\" on the PC") : N_("Plug the USB cable"))
                          : !ble && UsbLink::lights() > 0 && (UsbLink::lights() & 2) ? N_("Caps Lock is on")
                                                                                     : nullptr;
    if (problem) {
        note(title, problem, -1);
        delay(1500);
        return;
    }
    note(title, N_("Typing..."), 10);
    const bool fr = french();
    if (what == 0 || what == 1) typeText(entry.user, fr);
    if (what == 4) tap(0x2B);
    if (what == 0) {
        tap(0x2B);  // Tab
        note(title, N_("Typing..."), 55);
        delay(60);
    }
    if (what == 0 || what == 2) typeText(entry.password, fr);
    if (what == 0) tap(0x28);  // Entree
    if (what == 3) {
        int left;
        String code = Vault::totp(entry.totp, time(nullptr), left);
        typeText(code, fr);
        Vault::wipe(code);
    }
    note(title, N_("Typing..."), 100);
    delay(250);
    lastKey = millis();
}

// ---------------------------------------------------------------- une entree

Next openEntry(int index) {
    Vault::Entry entry;
    const String title = fit(Vault::name(index), 128);
    if (!Vault::read(index, entry)) {
        note(title, N_("Damaged vault"), -1);
        delay(1500);
        return Next::Back;
    }
    static const char* const LABELS[] = {N_("User name + password"), N_("User name"), N_("Password"), N_("2FA code")};
    const int count = entry.totp.length() ? 4 : 3;
    int selected = 0;
    String drawn;  // ce qui change chaque seconde
    bool redraw = true;
    CardputerWifi::clearEscape();
    for (;;) {
        const uint32_t wait = idle() ? 0 : (LOCK_MS - (millis() - lastKey)) / 1000;
        int left = 0;
        const time_t now = time(nullptr);
        String code = count == 4 ? (now > 1700000000 ? Vault::totp(entry.totp, now, left) : String()) : String();
        if (code.length() == 6) code = code.substring(0, 3) + " " + code.substring(3);
        const String clock = String(wait / 60) + ":" + (wait % 60 < 10 ? "0" : "") + String(wait % 60);
        if (redraw || clock + code != drawn) {
            redraw = false;
            drawn = clock + code;
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
                header(title, clock);
                lcd.setTextColor(SOFT);
                lcd.drawString(fit(entry.user, 224), 8 + x, 24 + y);
                for (int i = 0; i < count; i++) {
                    const int top = LIST_TOP - 2 + i * ROW + y;
                    if (i == selected) lcd.fillRoundRect(3 + x, top, 234, 20, 4, color());
                    lcd.setTextColor(i == selected ? BLACK : WHITE);
                    lcd.drawString(tr(LABELS[i]), 12 + x, top + 2);
                    if (i == 3) {
                        lcd.setTextColor(i == selected ? BLACK : color());
                        lcd.drawRightString(code.length() ? code : String("-"), 228 + x, top + 2);
                    }
                }
            });
        }
        Vault::wipe(code);
        const CardputerWifi::Keys keys = readKeys();
        if (keys.esc) return Next::Menu;
        if (idle()) return Next::Lock;
        if (keys.del) return Next::Back;
        int what = keys.tab ? 4 : keys.enter ? selected : -1;  // Tab : passer au champ suivant du PC
        for (char c : keys.word) {
            const char low = c >= 'A' && c <= 'Z' ? c + 32 : c;
            if (c == ';') selected = (selected + count - 1) % count, redraw = true;
            else if (c == '.') selected = (selected + 1) % count, redraw = true;
            else if (low == 'l') what = 1;
            else if (low == 'p') what = 2;
            else if (low == 't' && count == 4) what = 3;
            else if (c == CardputerWifi::HELP_KEY) {
                if (!help()) return Next::Menu;
                redraw = true;
            } else if (c == CardputerWifi::OPTIONS_KEY) {
                options();
                redraw = true;
            }
        }
        if (what >= 0) {
            // Sans l'heure, pas de code a taper
            if (what != 3 || time(nullptr) > 1700000000) send(title, entry, what);
            CardputerWifi::clearEscape();
            redraw = true;
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- la liste

// Minuscules sans accents, pour la recherche
String plain(const char* text) {
    String out;
    for (const uint8_t* at = reinterpret_cast<const uint8_t*>(text); *at; at++) {
        if (*at == 0xC3 && at[1]) {
            static const char FOLD[] = "aaaaaaaceeeeiiiidnooooo.ouuuuy..aaaaaaaceeeeiiiidnooooo.ouuuuy.y";
            out += FOLD[*++at & 0x3F];
        } else {
            out += char(tolower(*at));
        }
    }
    return out;
}

Next list() {
    String search;
    std::vector<int> found;
    int selected = 0, first = 0;
    bool filter = true, redraw = true;
    CardputerWifi::clearEscape();
    for (;;) {
        if (filter) {
            filter = false;
            found.clear();
            const String wanted = plain(search.c_str());
            for (int i = 0; i < Vault::count(); i++) {
                if (!wanted.length() || plain(Vault::name(i)).indexOf(wanted) >= 0) found.push_back(i);
            }
            selected = first = 0;
            redraw = true;
        }
        const int count = found.size();
        if (redraw) {
            redraw = false;
            first = max(0, max(min(first, selected), selected - ROWS + 1));
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
                header(tr("VAULT"), String(count) + " / " + String(Vault::count()));
                lcd.drawRoundRect(4 + x, 23 + y, 232, 20, 4, LINE);
                lcd.setTextColor(WHITE);
                lcd.drawString(fit(search + "_", 220), 11 + x, 25 + y);
                for (int row = 0; row < ROWS && first + row < count; row++) {
                    const int index = first + row, top = LIST_TOP + row * ROW + y;
                    if (index == selected) lcd.fillRoundRect(3 + x, top, 231, 20, 4, color());
                    lcd.setTextColor(index == selected ? BLACK : WHITE);
                    lcd.drawString(fit(Vault::name(found[index]), 210), 12 + x, top + 2);
                }
                if (count > ROWS) {
                    const int span = ROWS * ROW, height = max(6, span * ROWS / count);
                    lcd.fillRect(236 + x, LIST_TOP + y + (span - height) * first / (count - ROWS), 3, height, color());
                }
            });
        }
        const CardputerWifi::Keys keys = readKeys();
        if (keys.esc) return Next::Menu;
        if (idle()) return Next::Lock;
        if (keys.del) {
            if (!search.length()) return Next::Menu;
            search.remove(search.length() - 1);
            filter = true;
        }
        if (keys.enter && count) {
            const Next next = openEntry(found[selected]);
            if (next != Next::Back) return next;
            CardputerWifi::clearEscape();
            redraw = true;
            continue;
        }
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (!help()) return Next::Menu;
                redraw = true;
            } else if (c == CardputerWifi::OPTIONS_KEY) {
                options();
                redraw = true;
            } else if (c == ';' || c == '.') {
                if (count) selected = (selected + (c == ';' ? count - 1 : 1)) % count, redraw = true;
            } else if (c >= ' ' && c < 127 && search.length() < 30) {
                search += c;
                filter = true;
            }
        }
        delay(10);
    }
}

}  // namespace

void runVault() {
    Widgets::openApp();
    M5Cardputer.Display.setFont(&Fonts::small);  // les largeurs de texte sont mesurees avec elle
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    if (!SD.exists(PATH)) {
        CardputerWifi::showAndWait("Vault", "No vault on the card");
        return;
    }
    const std::vector<String> links = {"USB", "Bluetooth"};
    const int choice = BLE_HID ? CardputerWifi::selectFromList("Vault", links, 0) : 0;
    if (choice < 0) return;
    ble = choice == 1;
    linked = false;
    // Les codes 2FA ont besoin de l'heure : prise tant que le reseau est la, puis il est coupe
    if (WiFi.status() == WL_CONNECTED) Dates::readClock("Vault");
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (ble && !BleLink::available()) {
        CardputerWifi::showAndWait("Restart for Bluetooth", "Then open Vault first");
        ESP.restart();
    }
    Screenshot::enable(false);  // aucune capture du coffre sur la carte
    M5Cardputer.Display.setFont(&Fonts::small);
    while (askPhrase()) {
        if (!linked) {
            if (ble) BleLink::begin("ZAB Input");
            else UsbLink::begin();
            linked = true;
        }
        const Next next = list();
        Vault::close();
        if (next != Next::Lock) break;
    }
    Vault::close();
    Screenshot::enable(true);
    if (linked) UsbLink::leave(ble);
}
