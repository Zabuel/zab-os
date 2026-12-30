// Le Cardputer comme clavier du PC ou du telephone, en USB ou en Bluetooth.
// Le PC applique sa propre disposition aux codes recus : on choisit ici laquelle
// (FR ou US) pour que le caractere imprime sur la touche soit celui qui sort.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <WiFi.h>
#include <algorithm>
#include <vector>

#include "apps.h"
#include "config.h"
#include "hidlink.h"
#include "player.h"
#include "usbport.h"
#include "widgets.h"
#include "screenshot.h"

namespace {

using namespace Widgets;

// Modificateurs d'un rapport clavier
constexpr uint8_t CTRL = 0x01, SHIFT_MOD = 0x02, ALT = 0x04, WIN = 0x08, ALTGR = 0x40;

struct Stroke {
    uint8_t usage;  // code de la touche, 0 : rien
    uint8_t mods;
    bool dead;  // accent en attente : une espace le fait sortir seul
};

Stroke usStroke(char c) {
    if (c >= 'a' && c <= 'z') return {uint8_t(0x04 + c - 'a'), 0, false};
    if (c >= 'A' && c <= 'Z') return {uint8_t(0x04 + c - 'A'), SHIFT_MOD, false};
    static const char PLAIN[] = "1234567890 -=[]\\;'`,./";
    static const char UPPER[] = "!@#$%^&*() _+{}|:\"~<>?";
    static const uint8_t USAGE[] = {0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2C,
                                    0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38};
    for (size_t i = 0; i < sizeof(USAGE); i++) {
        if (PLAIN[i] == c) return {USAGE[i], 0, false};
        if (UPPER[i] == c) return {USAGE[i], uint8_t(c == ' ' ? 0 : SHIFT_MOD), false};
    }
    return {0, 0, false};
}

// PC en AZERTY francais
Stroke frStroke(char c) {
    const bool capital = c >= 'A' && c <= 'Z';
    const char low = capital ? c + 32 : c;
    if (low >= 'a' && low <= 'z') {
        const uint8_t usage = low == 'a' ? 0x14 : low == 'q' ? 0x04 : low == 'z' ? 0x1A
                              : low == 'w' ? 0x1D : low == 'm' ? 0x33 : 0x04 + low - 'a';
        return {usage, uint8_t(capital ? SHIFT_MOD : 0), false};
    }
    if (c >= '1' && c <= '9') return {uint8_t(0x1E + c - '1'), SHIFT_MOD, false};
    struct Key {
        char c;
        uint8_t usage, mods;
    };
    static const Key KEYS[] = {
        {'0', 0x27, SHIFT_MOD}, {' ', 0x2C, 0},      {'&', 0x1E, 0},         {'"', 0x20, 0},
        {'\'', 0x21, 0},        {'(', 0x22, 0},      {'-', 0x23, 0},         {'_', 0x25, 0},
        {')', 0x2D, 0},         {'=', 0x2E, 0},      {'+', 0x2E, SHIFT_MOD}, {'~', 0x1F, ALTGR},
        {'#', 0x20, ALTGR},     {'{', 0x21, ALTGR},  {'[', 0x22, ALTGR},     {'|', 0x23, ALTGR},
        {'`', 0x24, ALTGR},     {'\\', 0x25, ALTGR}, {'^', 0x26, ALTGR},     {'@', 0x27, ALTGR},
        {']', 0x2D, ALTGR},     {'}', 0x2E, ALTGR},  {'$', 0x30, 0},         {'*', 0x31, 0},
        {'%', 0x34, SHIFT_MOD}, {',', 0x10, 0},      {'?', 0x10, SHIFT_MOD}, {';', 0x36, 0},
        {'.', 0x36, SHIFT_MOD}, {':', 0x37, 0},      {'/', 0x37, SHIFT_MOD}, {'!', 0x38, 0},
        {'<', 0x64, 0},         {'>', 0x64, SHIFT_MOD},
    };
    for (const Key& key : KEYS) {
        if (key.c == c) return {key.usage, key.mods, c == '~' || c == '`'};
    }
    return {0, 0, false};
}

// Ce que donne la touche "value" (sans et avec Shift) selon les modificateurs
Stroke strokeFor(const KeyValue_t& value, bool fn, bool shift, bool control, bool french) {
    const uint8_t code = value.value_first;
    const uint8_t held = shift ? SHIFT_MOD : 0;
    if (code == KEY_ENTER) return {0x28, held, false};
    if (code == KEY_TAB) return {0x2B, held, false};
    if (code == KEY_BACKSPACE) return {uint8_t(fn ? 0x4C : 0x2A), held, false};
    // La touche en haut a gauche est Echap ; avec Shift seul elle donne "~"
    if (code == '`' && !fn && (!shift || control)) return {0x29, held, false};
    if (fn) {
        if (code == ';') return {0x52, held, false};  // fleches
        if (code == '.') return {0x51, held, false};
        if (code == ',') return {0x50, held, false};
        if (code == '/') return {0x4F, held, false};
        static const char ROW[] = "1234567890-=";  // F1 a F12
        for (int i = 0; i < 12; i++) {
            if (code == ROW[i]) return {uint8_t(0x3A + i), held, false};
        }
        if (french) {
            if (code == 'e') return {0x1F, held, false};  // é
            if (code == 'r') return {0x24, held, false};  // è
            if (code == 'a') return {0x27, held, false};  // à
            if (code == 'c') return {0x26, held, false};  // ç
            if (code == 'u') return {0x34, held, false};  // ù
        }
        return {0, 0, false};
    }
    // Raccourcis (Ctrl+C...) : la touche elle-meme, Shift ajoute a part
    const char c = control ? value.value_first : shift ? value.value_second : value.value_first;
    Stroke stroke = french ? frStroke(c) : usStroke(c);
    if (control) {
        // Ctrl sur un chiffre ou une lettre : pas d'AltGr ni de Shift en plus
        stroke.mods = held;
        stroke.dead = false;
    }
    return stroke;
}

struct Held {
    Point2D_t position;
    Stroke stroke;
};

struct Link {
    bool ble;
    bool connected() const { return ble ? BleLink::connected() : UsbLink::connected(); }
    void send(uint8_t mods, const uint8_t keys[6]) const {
        ble ? BleLink::send(mods, keys) : UsbLink::send(mods, keys);
    }
};

void drawStatus(bool connected) {
    CardputerWifi::buffered(0, 34, 240, 30, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int top = 34 + CardputerWifi::dy();
        lcd.fillRect(0, top, 240, 30, BLACK);
        lcd.setFont(&Fonts::bold12);
        lcd.setTextColor(connected ? Player::color() : DARKGREY);
        lcd.drawCentreString(tr(connected ? N_("Connected") : N_("Waiting...")), 120, top + 4);
        lcd.setFont(&Fonts::small);
    });
}

void drawScreen(const Link& link, bool french) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    drawHeader("KEYBOARD", link.ble ? "Bluetooth" : "USB");
    drawStatus(link.connected());
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(String(tr("PC layout")) + " : " + (french ? "FR" : "US"), 120, 72);
    lcd.setTextColor(DARKGREY);
    char text[64];
        snprintf(text, sizeof(text), "%s", tr("Plug the USB cable"));
    if (link.ble) BleLink::report(text, sizeof(text));
    if (link.ble && BleLink::unpaired(text)) snprintf(text, sizeof(text), "%s", tr("Pair \"ZAB Input\" on the PC"));
    lcd.drawCentreString(text, 120, 92);
    lcd.drawString(tr("Fn + Esc : Restart"), 8, 119);
    lcd.drawRightString(tr("Fn + H : Help"), 232, 119);
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Opt : Windows key",
        "Fn + Opt : Dark screen",
        "Fn + ; . , / : Arrows",
        "Fn + 1 ... = : F1 to F12",
        "Fn + Esc : Quit (restart)",
        "Fn + Del : Delete",
        "Fn + e r a c u : French accents",
        "Fn + L : FR / US layout",
        "Fn + P : Forget pairings",
        "Del : Close this help",
    };
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0, false);
}

void loopUi(const Link& link) {
    auto& keyboard = M5Cardputer.Keyboard;
    auto& lcd = M5Cardputer.Display;
    bool french = Config::getString("kbdLayout", "FR") != "US";
    bool help = false, dark = false, linked = link.connected();
    uint32_t seen = 0;  // dernier diagnostic Bluetooth affiche
    std::vector<Point2D_t> previous = keyboard.keyList();  // Entree du menu ignoree
    std::vector<Held> held;
    uint8_t sentMods = 0, sentKeys[6] = {0};

    drawScreen(link, french);
    while (true) {
        M5Cardputer.update();
        Screenshot::poll();
        const std::vector<Point2D_t> pressed = keyboard.keyList();
        auto isIn = [](const std::vector<Point2D_t>& list, const Point2D_t& p) {
            return std::find(list.begin(), list.end(), p) != list.end();
        };

        bool fn = false, shift = false, control = false, alt = false, win = false;
        for (const Point2D_t& position : pressed) {
            const uint8_t code = keyboard.getKeyValue(position).value_first;
            fn = fn || code == KEY_FN;
            shift = shift || code == KEY_LEFT_SHIFT;
            control = control || code == KEY_LEFT_CTRL;
            alt = alt || code == KEY_LEFT_ALT;
            win = win || code == KEY_OPT;
        }
        held.erase(std::remove_if(held.begin(), held.end(),
                                  [&](const Held& h) { return !isIn(pressed, h.position); }),
                   held.end());

        bool tapSpace = false;
        for (const Point2D_t& position : pressed) {
            if (isIn(previous, position)) continue;
            const KeyValue_t value = keyboard.getKeyValue(position);
            const uint8_t code = value.value_first;
            if (dark) {  // la touche qui rallume n'est pas transmise
                dark = false;
                lcd.setBrightness(Player::brightness * 255 / 100);
                continue;
            }
            if (help) {
                if (code == KEY_BACKSPACE || code == '`' || (code == 'h' && fn)) {
                    help = false;
                    drawScreen(link, french);
                }
                Player::scrollHelp(code);
                continue;
            }
            if (code == KEY_FN || code == KEY_LEFT_SHIFT || code == KEY_LEFT_CTRL ||
                code == KEY_LEFT_ALT) {
                continue;
            }
            if (code == KEY_OPT) {
                if (fn) {
                    dark = true;
                    win = false;
                    lcd.setBrightness(0);
                }
                continue;
            }
            if (code == '`' && fn) {  // retour : redemarrage
                const uint8_t none[6] = {0};
                link.send(0, none);
                delay(50);
                return;
            }
            if (fn && code == 'h') {
                help = true;
                drawHelpScreen();
                continue;
            }
            if (fn && code == 'p' && link.ble) {
                BleLink::forget();
                continue;
            }
            if (fn && code == 'l') {
                french = !french;
                Config::set("kbdLayout", french ? "FR" : "US");
                drawScreen(link, french);
                continue;
            }
            const Stroke stroke = strokeFor(value, fn, shift, control, french);
            if (!stroke.usage) continue;
            held.push_back({position, stroke});
            tapSpace = tapSpace || stroke.dead;
        }
        previous = pressed;

        uint8_t mods = 0, keys[6] = {0};
        if (!help && !dark) {
            mods = (control ? CTRL : 0) | (alt ? ALT : 0) | (win ? WIN : 0);
            // Shift et AltGr : ceux qu'exige la derniere touche, sinon Shift tenu
            mods |= held.empty() ? (shift ? SHIFT_MOD : 0) : held.back().stroke.mods;
            const size_t skip = held.size() > 6 ? held.size() - 6 : 0;
            for (size_t i = skip; i < held.size(); i++) keys[i - skip] = held[i].stroke.usage;
        }
        if (mods != sentMods || memcmp(keys, sentKeys, 6)) {
            link.send(mods, keys);
            sentMods = mods;
            memcpy(sentKeys, keys, 6);
        }
        if (tapSpace) {
            const uint8_t space[6] = {0x2C}, none[6] = {0};
            delay(10);
            link.send(0, none);
            delay(10);
            link.send(0, space);
            delay(10);
            link.send(0, none);
            held.clear();
            sentMods = 0;
            memset(sentKeys, 0, 6);
        }

        if (link.ble && !help && BleLink::changes() != seen) {
            seen = BleLink::changes();
            drawScreen(link, french);
        }

        if (link.connected() != linked) {
            linked = link.connected();
            sentMods = 0;
            memset(sentKeys, 0, 6);
            if (!help) drawStatus(linked);
        }
        delay(5);
    }
}

}  // namespace

void runKeyboard() {
    openApp();
    CardputerWifi::beginSD();
    const std::vector<String> modes = {"USB", "Bluetooth"};
    const int choice = CardputerWifi::selectFromList("Keyboard", modes, 0);
    if (choice < 0) return;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    const Link link{choice == 1};
    if (link.ble && !BleLink::available()) {
        CardputerWifi::showAndWait("Restart for Bluetooth", "Then open Keyboard first");
        ESP.restart();
    }
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setFont(&Fonts::small);
    if (link.ble) BleLink::begin("ZAB Input");
    else UsbLink::begin();
    loopUi(link);
    restartFromUsb();  // ni l'USB ni le Bluetooth ne s'arretent proprement
}
