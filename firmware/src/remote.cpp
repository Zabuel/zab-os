// Telecommande infrarouge. Chaque TV est un fichier JSON de /zab/remote : le
// protocole, l'adresse et un code par touche.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <ArduinoJson.h>
#include <CardputerWifiUI.h>
#include <SD.h>

#include "apps.h"
#include "browser.h"
#include "config.h"
#include "defaults_remote.h"
#include "player.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

// ---------------------------------------------------------------- emission

constexpr int IR_PIN = 44;
constexpr int IR_CHANNEL = 2;       // PWM ; l'ecran en utilise une autre
constexpr uint32_t CARRIER = 38000;  // Hz

void mark(uint32_t us) {
    ledcWrite(IR_CHANNEL, 85);  // un tiers du temps allume
    delayMicroseconds(us);
}

void space(uint32_t us) {
    ledcWrite(IR_CHANNEL, 0);
    delayMicroseconds(us);
}

// Bits de poids faible en tete, la duree du silence donne la valeur
void sendBits(uint32_t data, int count, uint32_t pulse, uint32_t zero, uint32_t one) {
    for (int i = 0; i < count; i++) {
        mark(pulse);
        space(data >> i & 1 ? one : zero);
    }
    mark(pulse);  // ferme le dernier bit
    ledcWrite(IR_CHANNEL, 0);
}

// RCA (TCL) : adresse de 4 bits, commande de 8, puis leurs complements. La
// trame est repetee, comme le fait la telecommande d'origine.
void sendRca(uint8_t address, uint8_t command) {
    const uint32_t data = (address & 0x0F) | uint32_t(command) << 4 |
                          uint32_t(~address & 0x0F) << 12 | uint32_t(uint8_t(~command)) << 16;
    for (int i = 0; i < 3; i++) {
        mark(4000);
        space(4000);
        sendBits(data, 24, 500, 1000, 2000);
        delay(8);
    }
}

// NEC etendu : "address" et "command" sont deux octets, envoyes dans l'ordre
void sendNec(uint16_t address, uint16_t command) {
    const uint32_t data = uint32_t(address >> 8) | uint32_t(address & 0xFF) << 8 |
                          uint32_t(command >> 8) << 16 | uint32_t(command & 0xFF) << 24;
    mark(9000);
    space(4500);
    sendBits(data, 32, 560, 560, 1690);
}

// ---------------------------------------------------------------- fichiers

JsonDocument remote;  // la TV choisie
String remoteName;    // nom de son fichier

void writeDefaults() {
    if (!listFiles(ZAB_REMOTE, ".json").empty()) return;
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_REMOTE);
    const std::pair<const char*, const char*> files[] = {
        {ZAB_REMOTE "/TCL.json", REMOTE_TCL},
        {ZAB_REMOTE "/TCL-Roku.json", REMOTE_TCL_ROKU},
    };
    for (const auto& one : files) {
        File file = SD.open(one.first, FILE_WRITE);
        if (file) file.print(one.second);
    }
}

bool valid(JsonDocument& document) {
    const String protocol = document["protocol"] | "";
    return (protocol == "rca" || protocol == "nec") && document["keys"].is<JsonObject>();
}

// Charge un fichier ; sinon garde la TCL integree. Faux si le fichier est refuse.
bool load(const String& name) {
    File file = SD.open(String(ZAB_REMOTE) + "/" + name, FILE_READ);
    if (file) {
        if (file.peek() == 0xEF) file.seek(3);  // BOM des editeurs Windows
        JsonDocument document;
        if (!deserializeJson(document, file) && valid(document)) {
            remote = document;
            remoteName = name;
            return true;
        }
    }
    deserializeJson(remote, REMOTE_TCL);
    remoteName = "";
    return false;
}

// Faux si cette TV n'a pas de code pour la touche
bool send(const String& key) {
    const char* code = remote["keys"][key] | "";
    if (!*code) return false;
    const uint32_t command = strtoul(code, nullptr, 16);
    const uint32_t address = strtoul(remote["address"] | "0", nullptr, 16);
    if (String(remote["protocol"] | "") == "nec") sendNec(address, command);
    else sendRca(address, command);
    return true;
}

// ---------------------------------------------------------------- ecran

// En capitales sans accents pour la police en pixels ; une autre ecriture (japonais) reste telle quelle
String capitals(const String& text) {
    static const char* const ACCENTS[][2] = {{"é", "E"}, {"è", "E"}, {"ê", "E"}, {"É", "E"}, {"à", "A"}, {"á", "A"},
                                             {"î", "I"}, {"í", "I"}, {"ó", "O"}, {"ú", "U"}, {"ñ", "N"}};
    String out = text;
    for (const auto& one : ACCENTS) out.replace(one[0], one[1]);
    out.toUpperCase();
    return out;
}

// La telecommande dessinee ; la touche qu'on vient d'envoyer s'allume un instant. Les couleurs sont fixes :
// avec la couleur du theme, un theme blanc ne montrait rien
template <class G>
void drawScheme(G& lcd, const String& message, const String& digits, int y) {
    constexpr int CX = 52, CY = 88, R = 46;
    constexpr uint16_t NAVY = 0x014B, PRESSED = 0xFFE0;
    lcd.fillCircle(CX, CY + y, R, NAVY);
    lcd.drawCircle(CX, CY + y, R, 0x3B7B);
    // haut et bas : le son ; gauche et droite : les chaines. Appuyee, la fleche grossit et devient jaune
    auto arrow = [&](const char* label, int ux, int uy) {
        const bool lit = message == label;
        const int tip = lit ? 45 : 42, base = lit ? 31 : 34, half = lit ? 12 : 8;
        lcd.fillTriangle(CX + ux * tip, CY + uy * tip + y, CX + ux * base + uy * half, CY + uy * base + ux * half + y,
                         CX + ux * base - uy * half, CY + uy * base - ux * half + y, lit ? PRESSED : WHITE);
    };
    arrow("Volume +", 0, -1);
    arrow("Volume -", 0, 1);
    arrow("Channel -", -1, 0);
    arrow("Channel +", 1, 0);
    lcd.setFont(&fonts::Font0);
    auto name = [&](const char* text, int x, int top, const char* label) {
        lcd.setTextColor(message == label ? PRESSED : WHITE);
        lcd.drawCentreString(text, x, top + y);
    };
    name("VOL +", CX, CY - 26, "Volume +");
    name("VOL -", CX, CY + 19, "Volume -");
    name("P-", CX - 22, CY - 3, "Channel -");
    name("P+", CX + 23, CY - 3, "Channel +");
    const bool ok = message == "OK";
    lcd.fillCircle(CX, CY + y, ok ? 13 : 11, ok ? PRESSED : BLACK);
    lcd.setTextColor(ok ? BLACK : WHITE);
    lcd.drawCentreString("OK", CX, CY - 3 + y);
    // les autres touches du clavier, chacune sa couleur ; appuyee, elle deborde et blanchit
    struct Key {
        const char* key;
        const char* label;
        uint16_t ink;
    };
    const Key keys[] = {{"O", N_("On / Off"), 0xD000}, {"M", N_("Mute"), 0x033F}, {"P", N_("Play / Pause"), 0x0500},
                        {"0-9", N_("Channel"), 0xFC00}};
    for (int i = 0; i < 4; i++) {
        const int top = 44 + 23 * i + y;
        const bool lit = message == keys[i].label;
        if (lit) lcd.fillRoundRect(115, top - 2, 32, 23, 7, keys[i].ink);
        lcd.fillRoundRect(118, top, 26, 19, 5, lit ? WHITE : keys[i].ink);
        lcd.setFont(&fonts::Font0);
        lcd.setTextColor(lit ? BLACK : WHITE);
        lcd.drawCentreString(keys[i].key, 131, top + 6);
        const bool number = i == 3 && digits.length();  // la chaine en cours de saisie
        const String label = number ? digits + " + OK" : capitals(tr(keys[i].label));
        bool ascii = true;
        for (size_t c = 0; c < label.length(); c++) ascii = ascii && uint8_t(label[c]) < 128;
        if (!ascii) lcd.setFont(&Fonts::small);
        lcd.setTextColor(number ? keys[i].ink : lit ? PRESSED : WHITE);
        lcd.drawString(label, 151, top + (ascii ? 6 : 2));
    }
}

void drawBody(const String& message, const String& digits) {
    CardputerWifi::buffered(0, 24, 240, 111, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 24 + y, 240, 111, BLACK);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(WHITE);
        // En haut, seulement ce que le dessin ne peut pas dire : une touche que cette TV ne connait pas
        if (message.startsWith("No ")) lcd.drawCentreString(tr(message.c_str()), 120, 24 + y);
        drawScheme(lcd, message, digits, y - 7);
    });
}

void drawScreen(const String& message, const String& digits) {
    String title = remote["name"] | "?";
    drawHeader("REMOTE", cut(plainText(title), 16));
    drawBody(message, digits);
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Up / Down : Volume",
        "Left / Right : Channel",
        "0-9 then Enter : Channel",
        "M : Mute",
        "O : On / Off",
        "P / Space : Play / Pause",
        "L : Select a TV",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

// Liste des fichiers ; vrai si une autre TV a ete chargee
bool chooseRemote() {
    const std::vector<String> files = listFiles(ZAB_REMOTE, ".json");
    if (files.empty()) {
        CardputerWifi::showAndWait("Remote", "No file in /zab/remote");
        return false;
    }
    std::vector<String> names;
    int selected = 0;
    for (const String& file : files) {
        if (file == remoteName) selected = names.size();
        names.push_back(plainText(file.substring(0, file.length() - 5)));
    }
    const int choice = CardputerWifi::selectFromList("Select a TV", names, selected);
    if (choice < 0) return false;
    if (!load(files[choice])) {
        CardputerWifi::showAndWait("Invalid file", "Built-in TCL used instead");
        return true;
    }
    Config::set("remote", remoteName);
    return true;
}

struct Action {
    const char* key;
    const char* label;
};

// Touche du clavier -> code a envoyer
Action actionOf(char c) {
    switch (c) {
        case ';': return {"vol_up", N_("Volume +")};
        case '.': return {"vol_down", N_("Volume -")};
        case '/': return {"ch_next", N_("Channel +")};
        case ',': return {"ch_prev", N_("Channel -")};
        case 'm': case 'M': return {"mute", N_("Mute")};
        case 'o': case 'O': return {"power", N_("On / Off")};
        case 'p': case 'P': case ' ': return {"play_pause", N_("Play / Pause")};
        default: return {nullptr, nullptr};
    }
}

}  // namespace

void runRemote() {
    openApp();
    writeDefaults();
    load(Config::getString("remote", "TCL.json"));
    ledcSetup(IR_CHANNEL, CARRIER, 8);
    ledcAttachPin(IR_PIN, IR_CHANNEL);
    ledcWrite(IR_CHANNEL, 0);

    String message = N_("Ready"), digits;
    bool help = false, redraw = true;
    char held = 0;            // fleche maintenue
    uint32_t nextRepeat = 0;  // et son prochain envoi

    uint32_t litUntil = 0;  // la touche allumee s'eteint
    auto press = [&](const Action& action) {
        message = send(action.key) ? action.label : N_("No code for this key");
        litUntil = millis() + 350;
        redraw = true;
    };

    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del, leave = false;
        if (!help && keys.del && digits.length()) {
            digits.remove(digits.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) {
                leave = true;
            } else if (c == CardputerWifi::HELP_KEY) {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
                continue;
            } else if (c == 'l' || c == 'L') {
                CardputerWifi::clearEscape();
                if (chooseRemote()) message = N_("Ready");
                leave = CardputerWifi::escaped();
                digits = "";
                M5Cardputer.Display.fillScreen(BLACK);
                redraw = true;
            } else if (isdigit((unsigned char)c)) {
                if (digits.length() < 4) digits += c;
                message = N_("Channel");
                litUntil = millis() + 350;
                redraw = true;
            } else if (actionOf(c).key) {
                press(actionOf(c));
                if (strchr(";.,/", c)) {
                    held = c;
                    nextRepeat = millis() + 500;
                }
            }
        }
        if (leave) break;
        if (!help && keys.enter) {
            if (digits.isEmpty()) {
                press({"ok", "OK"});
            } else {
                // Les chiffres puis OK, comme sur la telecommande
                message = "OK";
                for (const char* p = digits.c_str(); *p; p++) {
                    if (!send(String(*p))) message = N_("No digits for this TV");
                    delay(250);
                }
                send("ok");
                digits = "";
                litUntil = millis() + 350;
                redraw = true;
            }
        }
        // Fleche maintenue : la commande se repete
        if (held && !M5Cardputer.Keyboard.isKeyPressed(held)) held = 0;
        if (held && !help && millis() >= nextRepeat) {
            press(actionOf(held));
            nextRepeat = millis() + 200;
        }

        if (litUntil && int32_t(millis() - litUntil) >= 0) {
            litUntil = 0;
            if (!message.startsWith("No ")) message = N_("Ready");
            redraw = true;
        }

        if (closeHelp) {
            help = false;
            redraw = true;
            M5Cardputer.Display.fillScreen(BLACK);
        }
        if (redraw && !help) {
            redraw = false;
            drawScreen(message, digits);
        }
        delay(10);
    }
    ledcDetachPin(IR_PIN);
}
