#include "CardputerWifiUI.h"

#include <algorithm>

#define N_(text) text  // texte a traduire, repere par l'outil de traduction

namespace CardputerWifi {
namespace {

const char* (*translator)(const char*) = nullptr;
const lgfx::IFont* uiFont = &fonts::Font2;
const char* T(const char* text) { return translator ? translator(text) : text; }
String atLeast() {
    char text[64];
    snprintf(text, sizeof(text), T("At least %d characters"), int(MIN_PIN));
    return text;
}

constexpr size_t MAX_PIN = 32;
uint16_t accent = YELLOW;
bool escapeSeen = false;
void (*idling)() = nullptr;
void (*everywhere)() = nullptr;
bool dark = false;
uint8_t litBrightness = 0;  // a retablir au reveil
lgfx::LovyanGFX* target = nullptr;  // image en cours de composition
int shiftX = 0, shiftY = 0;

// Memoire laissee aux autres taches (audio, reseau) pendant la composition
constexpr size_t SPARE = 30000;

void show(const String& heading, const String& body, const String& footer) {
    auto& lcd = gfx();
    lcd.fillScreen(BLACK);
    lcd.setTextColor(accent, BLACK);
    lcd.drawString(T(heading.c_str()), 4, 0);
    lcd.setTextColor(WHITE, BLACK);
    lcd.drawString(T(body.c_str()), 4, 40);
    lcd.setTextColor(DARKGREY, BLACK);
    lcd.drawString(T(footer.c_str()), 4, lcd.height() - 16);
    lcd.setTextColor(WHITE, BLACK);
}

void pause(const String& heading, const String& body) {
    show(heading, body, N_("Press Enter"));
    while (true) {
        const Keys keys = readKeys();
        if (keys.enter || keys.esc) return;
        delay(10);
    }
}

// Saisie masquee. Renvoie false si Tab est presse, ou Del sur une saisie vide
// quand delCancels.
bool enterPin(const String& heading, const String& footer, String& pin, bool delCancels = false) {
    pin = "";
    bool redraw = true;
    while (true) {
        if (redraw) {
            String stars;
            for (size_t i = 0; i < pin.length(); i++) stars += '*';
            buffered(0, 0, 240, 135, [&]() { show(heading, stars, footer); });
            redraw = false;
        }
        Keys keys = readKeys();
        if (keys.esc) return false;
        if (keys.tab || (delCancels && keys.del && pin.isEmpty())) return false;
        if (keys.enter && !pin.isEmpty()) return true;
        if (keys.del && !pin.isEmpty()) {
            pin.remove(pin.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (pin.length() < MAX_PIN) {
                pin += c;
                redraw = true;
            }
        }
        delay(10);
    }
}

bool testSaved() {
    auto& lcd = M5Cardputer.Display;
    std::vector<String> lines;
    auto draw = [&]() {
        show(N_("Wi-Fi connection"), "", N_("Del : stop"));
        size_t first = lines.size() > 6 ? lines.size() - 6 : 0;
        for (size_t i = first; i < lines.size(); i++) {
            lcd.drawString(lines[i], 4, 20 + (i - first) * 17);
        }
    };
    show(N_("Searching..."), "", "");

    bool connected = connectSaved(
        [&](const String& ssid, Attempt attempt) {
            const String text = String(T("Testing")) + " [" + ssid.substring(0, 16) + "]...";
            if (attempt == Attempt::Testing) lines.push_back(text);
            else lines.back() = text + (attempt == Attempt::Ok ? "OK" : T("Fail"));
            draw();
        },
        []() {
            const Keys keys = readKeys();
            return keys.del || keys.esc;
        });
    if (!lines.empty()) delay(1000);
    return connected;
}

bool confirmErase() {
    show(N_("Forgot PIN?"), N_("Erase saved networks?"), N_("Enter : erase  Del : cancel"));
    while (true) {
        Keys keys = readKeys();
        if (keys.enter) return true;
        if (keys.del || keys.esc) return false;
        delay(10);
    }
}

}  // namespace

lgfx::LovyanGFX& gfx() {
    if (target) return *target;
    return M5Cardputer.Display;
}

int dx() { return shiftX; }
int dy() { return shiftY; }

void buffered(int x, int y, int w, int h, const std::function<void()>& draw) {
    if (target) {  // deja dans une image plus grande
        draw();
        return;
    }
    auto& screen = M5Cardputer.Display;
    M5Canvas canvas(&screen);
    canvas.setColorDepth(16);
    const size_t needed = size_t(w) * h * 2;
    if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < needed + SPARE ||
        !canvas.createSprite(w, h)) {
        draw();
        return;
    }
    canvas.fillScreen(BLACK);
    canvas.setFont(screen.getFont());
    target = &canvas;
    shiftX = -x;
    shiftY = -y;
    draw();
    target = nullptr;
    shiftX = shiftY = 0;
    canvas.pushSprite(x, y);
}

// Compare les touches physiques et non les caracteres : relacher Shift avant la
// lettre ne doit pas ajouter un second caractere.
void wakeScreen() {
    if (!dark) return;
    dark = false;
    M5Cardputer.Display.setBrightness(litBrightness);
}

void sleepScreen() {
    if (dark) return;
    dark = true;
    litBrightness = M5Cardputer.Display.getBrightness();
    M5Cardputer.Display.setBrightness(0);
}

bool screenAsleep() { return dark; }

Keys readKeys() {
    static std::vector<Point2D_t> previous;
    if (idling) idling();
    if (everywhere) everywhere();
    M5Cardputer.update();
    auto& keyboard = M5Cardputer.Keyboard;
    const bool upper = keyboard.keysState().shift || keyboard.keysState().ctrl ||
                       keyboard.capslocked();

    Keys pressed;
    bool off = false;
    if (dark) {
        for (const Point2D_t& position : keyboard.keyList()) {
            if (std::find(previous.begin(), previous.end(), position) == previous.end()) {
                wakeScreen();
            }
        }
        previous = keyboard.keyList();
        return pressed;
    }
    for (const Point2D_t& position : keyboard.keyList()) {
        if (std::find(previous.begin(), previous.end(), position) != previous.end()) {
            continue;
        }
        const KeyValue_t value = keyboard.getKeyValue(position);
        const uint8_t code = value.value_first;
        if (code == KEY_OPT) {
            off = true;
        } else if (code == KEY_ENTER) {
            pressed.enter = true;
        } else if (code == KEY_BACKSPACE) {
            pressed.del = true;
        } else if (code == KEY_TAB) {
            pressed.tab = true;
        } else if (code == '`' && !upper && !keyboard.keysState().fn) {
            pressed.esc = escapeSeen = true;
            pressed.word.push_back('`');  // les applis la reconnaissent ainsi
        } else if (code >= ' ' && code < 0x7F) {  // ignore Fn, Shift, Ctrl, Alt, Opt
            pressed.word.push_back(upper ? value.value_second : value.value_first);
        }
    }
    previous = keyboard.keyList();
    if (off) {
        sleepScreen();
        return Keys();
    }
    return pressed;
}

void setAccentColor(uint16_t color) { accent = color; }
uint16_t accentColor() { return accent; }
void clearEscape() { escapeSeen = false; }
void setIdle(void (*idle)()) { idling = idle; }
void setTranslator(const char* (*translate)(const char*)) { translator = translate; }
void setUiFont(const lgfx::IFont* font) { uiFont = font; }
void setAlways(void (*always)()) { everywhere = always; }
bool escaped() { return escapeSeen; }

void showAndWait(const String& heading, const String& body) {
    pause(heading, body);
}

int selectFromList(const String& title, const std::vector<String>& items,
                   int selected) {
    constexpr int VISIBLE = 6, ROW = 17;
    const int count = items.size();
    if (!count) return -1;
    selected = std::max(0, std::min(selected, count - 1));
    int first = 0;
    bool redraw = true;
    while (true) {
        if (redraw) {
            first = std::min(first, selected);
            first = std::max(first, selected - VISIBLE + 1);
            buffered(0, 0, 240, 135, [&]() {
                show(title, "", N_("Enter : OK  Del : back  Esc : menu"));
                for (int row = 0; row < VISIBLE && first + row < count; row++) {
                    int index = first + row;
                    gfx().drawString((index == selected ? "> " : "  ") + items[index], 4,
                                     20 + row * ROW);
                }
            });
            redraw = false;
        }
        Keys keys = readKeys();
        if (keys.enter) return selected;
        if (keys.del || keys.esc) return -1;
        for (char c : keys.word) {
            if (c == ';') selected = (selected + count - 1) % count;  // fleche haut
            if (c == '.') selected = (selected + 1) % count;          // fleche bas
            redraw = true;
        }
        delay(10);
    }
}

bool autoConnect() {
    setLandscape();
    auto& lcd = M5Cardputer.Display;
    lcd.setFont(uiFont);

    if (!beginSD()) {
        pause(N_("No SD card"), N_("No Wi-Fi available"));
        return false;
    }
    if (!promptUnlock()) return false;
    if (load().empty()) return false;

    return testSaved();
}

void connectWifi() {
    setLandscape();
    M5Cardputer.Display.setFont(uiFont);
    while (true) {
        if (!beginSD()) {
            pause(N_("No SD card"), N_("Insert the card"));
        } else if (!hasPin() || !promptUnlock(false) || load().empty()) {
            pause(N_("No saved network"), N_("Run Wi-Fi Setup first"));
        } else if (testSaved()) {
            return;
        } else {
            pause(N_("Not connected"), N_("Press Enter to retry"));
        }
    }
}

void setLandscape() {
    auto& lcd = M5Cardputer.Display;
    lcd.setRotation(1);
    // Depuis M5GFX 0.3.2 le paysage est la rotation 0
    if (lcd.width() < lcd.height()) lcd.setRotation(0);
}

bool confirmPin() {
    int failures = 0;
    while (true) {
        String pin;
        if (!enterPin(N_("PIN code"), N_("Enter : OK  Del : back"), pin, true)) return false;
        show(N_("Checking..."), "", "");
        if (unlock(pin)) return true;
        failures++;
        show(N_("Wrong PIN"), "", "");
        delay(1000 * std::min(failures, 10));
    }
}

bool promptUnlock(bool allowSetup, const char* custom) {
    int failures = 0;
    while (!isUnlocked()) {
        String pin;
        if (!hasPin() && !allowSetup) return false;
        if (hasPin()) {
            const char* footer = custom ? custom : allowSetup ? N_("Enter : OK  Tab : forgot PIN") : N_("Enter : OK");
            if (!enterPin(N_("PIN code"), footer, pin)) {
                if (escaped()) return false;
                if (!allowSetup) continue;
                if (confirmErase() && !erase()) {
                    pause(N_("Error"), N_("Cannot read SD card"));
                    return false;
                }
                continue;
            }
            show(N_("Checking..."), "", "");
            if (!unlock(pin)) {
                // Attente croissante entre les essais
                failures++;
                show(N_("Wrong PIN"), "", "");
                delay(1000 * std::min(failures, 10));
            }
        } else {
            if (!enterPin(N_("Create a PIN"),
                          atLeast(), pin)) {
                if (escaped()) return false;
                continue;
            }
            if (pin.length() < MIN_PIN) {
                pause(N_("PIN too short"), atLeast());
                continue;
            }
            String again;
            if (!enterPin(N_("Confirm PIN"), N_("Enter : OK"), again)) {
                if (escaped()) return false;
                continue;
            }
            if (again != pin) {
                pause(N_("PINs do not match"), N_("Try again"));
                continue;
            }
            show(N_("Creating..."), "", "");
            if (!createPin(pin)) {
                pause(N_("Error"), N_("Cannot write to SD card"));
                return false;
            }
        }
    }
    return true;
}

void promptChangePin() {
    if (!hasPin()) {
        showAndWait(N_("Change PIN"), N_("No PIN yet"));
        return;
    }
    // Le code actuel est redemande meme s'il a deja ete saisi
    int failures = 0;
    String current;
    while (true) {
        if (!enterPin(N_("Current PIN"), N_("Enter : OK  Del : back"), current, true)) return;
        show(N_("Checking..."), "", "");
        if (unlock(current)) break;
        failures++;
        show(N_("Wrong PIN"), "", "");
        delay(1000 * std::min(failures, 10));
    }
    while (true) {
        String pin, again;
        if (!enterPin(N_("New PIN"), atLeast(), pin, true)) return;
        if (pin.length() < MIN_PIN) {
            pause(N_("PIN too short"), atLeast());
            continue;
        }
        if (!enterPin(N_("Confirm new PIN"), N_("Enter : OK  Del : back"), again, true)) {
            if (escaped()) return;
            continue;
        }
        if (again != pin) {
            pause(N_("PINs do not match"), N_("Try again"));
            continue;
        }
        show(N_("Encrypting..."), "", "");
        if (changePin(pin)) {
            showAndWait(N_("Change PIN"), N_("PIN changed"));
        } else {
            showAndWait(N_("PIN not changed"), N_("Check the SD card"));
        }
        return;
    }
}

}  // namespace CardputerWifi
