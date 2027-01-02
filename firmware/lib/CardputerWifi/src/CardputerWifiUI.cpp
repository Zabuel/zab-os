#include <math.h>
#include <memory>
#include "CardputerWifiUI.h"

#include <algorithm>
#include <atomic>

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
bool (*fnFilter)(char) = nullptr;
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

// Le pave numerique : un chiffre allume sa touche et joue sa note
void drawPinPad(const String& heading, const String& footer, int length, char lit) {
    static const char KEYS[] = "123456789 0 ";
    static const uint16_t INKS[10] = {0x780F, 0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x07FF, 0x35FF, 0x001F, 0xA11F, 0xF81F};
    auto& lcd = gfx();
    const int oy = dy();  // dessine par bandes : tout est decale du haut de la bande
    lcd.fillScreen(BLACK);
    for (int i = 0; i < 12; i++) {
        const char key = KEYS[i];
        if (key == ' ') continue;
        const int x = 6 + i % 3 * 40, y = 12 + i / 3 * 28 + oy;  // le pave au milieu de la hauteur
        const uint16_t ink = INKS[key - '0'];
        if (key == lit) {
            lcd.fillRoundRect(x, y, 37, 26, 6, ink);
            lcd.setTextColor(BLACK);
        } else {
            lcd.fillRoundRect(x, y, 37, 26, 6, 0x18E3);
            lcd.drawRoundRect(x, y, 37, 26, 6, ink);
            lcd.setTextColor(WHITE);
        }
        lcd.drawCentreString(String(key), x + 18, y + 5);
    }
    // Les etoiles du code, centrees dans leur cadre (5 points de marge) : six par ligne, quatre lignes au plus
    // Le cadre en bas a droite, son bas au niveau de la touche 0 ; un long code l'allonge vers le haut
    constexpr int STAR_W = 14, PITCH = 16, PAD = 5, BOX_X = 131, BOX_W = 104;
    const int BOTTOM = 122 + oy;
    const int shown = std::min(length, 24), rows = std::max(1, (shown + 5) / 6);
    const int height = rows * PITCH - (PITCH - STAR_W) + 2 * PAD + 2, top = BOTTOM - height;
    // Au-dessus du cadre : le titre, puis s'il y a lieu une precision encore plus haut.
    // Un texte trop long passe sur deux lignes ; renvoie le haut de ce qui est ecrit
    constexpr int CENTRE = BOX_X + BOX_W / 2, ROOM = 2 * (238 - CENTRE);
    auto above = [&](const String& text, int below, uint16_t ink) {
        int cut = -1;
        if (lcd.textWidth(text) > ROOM) {
            const int middle = text.length() / 2;
            for (int i = 0; i < int(text.length()); i++) {
                if (text[i] == ' ' && (cut < 0 || abs(i - middle) < abs(cut - middle))) cut = i;
            }
        }
        const int from = below - (cut < 0 ? 16 : 32);
        if (from < oy) return below;  // plus de place
        lcd.setTextColor(ink);
        if (cut < 0) {
            lcd.drawCentreString(text, CENTRE, from);
        } else {
            lcd.drawCentreString(text.substring(0, cut), CENTRE, from);
            lcd.drawCentreString(text.substring(cut + 1), CENTRE, from + 16);
        }
        return from;
    };
    const int title = above(T(heading.c_str()), top - 3, accent);
    lcd.drawRoundRect(BOX_X, top, BOX_W, height, 4, accent);
    for (int i = 0; i < shown; i++) {
        static const uint8_t STAR[] = {0x08, 0x08, 0x7F, 0x3E, 0x1C, 0x36, 0x22};  // en gros pixels
        const int row = i / 6, inRow = std::min(6, shown - row * 6);
        const int x = BOX_X + (BOX_W - (inRow * PITCH - (PITCH - STAR_W))) / 2 + i % 6 * PITCH;
        const int y = top + 1 + PAD + row * PITCH;
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 7; c++) {
                if (STAR[r] & 64 >> c) lcd.fillRect(x + c * 2, y + r * 2, 2, 2, accent);
            }
        }
    }
    // Ce qu'il faut savoir, jamais le mode d'emploi habituel
    String note = footer;
    if (note.startsWith("Enter : OK")) note = "";
    if (note.length()) above(T(note.c_str()), title - 6, DARKGREY);
}

// Les touches de la saisie du code, ouvertes par H
void drawPinHelp(const String& footer, bool delCancels) {
    auto& lcd = gfx();
    const int oy = dy();
    lcd.fillScreen(BLACK);
    lcd.setTextColor(accent);
    lcd.drawString(T("Help"), 4, oy);
    int y = 22 + oy;
    auto line = [&](const char* text, uint16_t ink = WHITE) {
        lcd.setTextColor(ink);
        lcd.drawString(T(text), 4, y);
        y += 16;
    };
    line(N_("0-9 : Type the code"));
    line(N_("Enter : OK"));
    line(N_("Del : Erase"));
    if (delCancels) line(N_("Del, nothing typed : Back"));
    if (footer.indexOf("Esc : Skip") >= 0) line(N_("Esc : Skip"));
    if (footer.indexOf("Tab") >= 0) {
        line(N_("Tab : forgot PIN"));
        line(N_("(erases the saved networks)"), DARKGREY);
    }
    lcd.setTextColor(DARKGREY);
    lcd.drawString(T("Del : Close this help"), 4, 118 + oy);
}

// Saisie masquee. Renvoie false si Tab est presse, ou Del sur une saisie vide
// quand delCancels.
bool enterPin(const String& heading, const String& footer, String& pin, bool delCancels = false) {
    static const int NOTES[10] = {1319, 523, 587, 659, 698, 784, 880, 988, 1047, 1175};  // 0 a 9
    pin = "";
    bool redraw = true, help = false;
    char lit = 0;
    uint32_t litUntil = 0;
    while (true) {
        if (lit && int32_t(millis() - litUntil) >= 0) {
            lit = 0;
            redraw = true;
        }
        if (redraw) {
            bufferedScreen([&]() {
                if (help) {
                    drawPinHelp(footer, delCancels);
                } else {
                    drawPinPad(heading, footer, pin.length(), lit);
                }
            });
            redraw = false;
        }
        Keys keys = readKeys();
        if (help) {
            // Del, H ou Esc ferment l'aide, sans rien effacer ni quitter la saisie
            bool close = keys.del || keys.esc;
            for (char c : keys.word) close = close || c == HELP_KEY;
            if (close) {
                help = false;
                redraw = true;
            }
            delay(10);
            continue;
        }
        if (std::find(keys.word.begin(), keys.word.end(), HELP_KEY) != keys.word.end()) {
            help = true;
            redraw = true;
            continue;
        }
        if (keys.esc) return false;
        if (keys.tab || (delCancels && keys.del && pin.isEmpty())) return false;
        if (keys.enter && !pin.isEmpty()) return true;
        if (keys.del && !pin.isEmpty()) {
            pin.remove(pin.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (c >= ' ' && pin.length() < MAX_PIN) {
                pin += c;
                redraw = true;
                const bool digit = c >= '0' && c <= '9';
                M5Cardputer.Speaker.tone(digit ? NOTES[c - '0'] : 440, 110);
                lit = digit ? c : 0;
                litUntil = millis() + 160;
            }
        }
        delay(10);
    }
}

// Un texte centre en gros pixels, avec une ombre ; les titres ondulent et sont plus hauts que larges, pour que le
// plus long tienne a la meme taille que les autres. La police en pixels n'a que l'ASCII : les accents sont dessines
// au-dessus de la lettre ; les autres ecritures (japonais) gardent la police de l'application, agrandie aussi
void pixelText(lgfx::LovyanGFX& lcd, const String& text, int y, int size, uint16_t ink, bool wave) {
    static const struct {
        uint8_t code;  // second octet UTF-8, apres 0xC3
        char base, mark;
    } ACCENTS[] = {{0xA9, 'e', '/'}, {0xA8, 'e', '`'}, {0xAA, 'e', '^'}, {0xBC, 'u', ':'}};
    String plain;
    String marks;
    bool pixels = true;
    for (size_t i = 0; i < text.length(); i++) {
        char letter = text[i], mark = ' ';
        if (uint8_t(letter) >= 128) {
            bool known = false;
            for (const auto& one : ACCENTS) {
                if (uint8_t(letter) == 0xC3 && i + 1 < text.length() && uint8_t(text[i + 1]) == one.code) {
                    letter = one.base;
                    mark = one.mark;
                    known = true;
                }
            }
            if (!known) pixels = false;
            else i++;
        }
        plain += letter;
        marks += mark;
    }
    const String& shown = pixels ? plain : text;
    const int tall = wave ? size + 1 : size;
    const auto* font = lcd.getFont();
    if (pixels) {
        lcd.setFont(&fonts::Font0);
        lcd.setTextSize(size, tall);
    } else {
        lcd.setTextSize(size);
    }
    int x = 120 - lcd.textWidth(shown) / 2;
    const float time = millis() / 130.0f;
    for (size_t i = 0, letter = 0; i < shown.length(); letter++) {
        size_t next = i + 1;
        while (next < shown.length() && (uint8_t(shown[next]) & 0xC0) == 0x80) next++;  // un caractere UTF-8 entier
        const String one = shown.substring(i, next);
        const int lift = wave ? int(lroundf(4 * sinf(time - letter * 0.7f))) : 0;
        const char mark = pixels ? marks[i] : ' ';
        for (int pass = 0; pass < 2; pass++) {  // l'ombre, puis la lettre
            const int off = pass ? 0 : 2;
            const uint16_t color = pass ? ink : 0x39E7;
            const int left = x + off + dx(), top = y + lift + off + dy();
            auto dot = [&](int column, int row) { lcd.fillRect(left + column * size, top + row * tall, size, tall, color); };
            lcd.setTextColor(color);
            lcd.drawString(one, left, top);
            if (mark == '/') dot(3, 0), dot(2, 1);
            if (mark == '`') dot(1, 0), dot(2, 1);
            if (mark == '^') dot(2, 0), dot(1, 1), dot(3, 1);
            if (mark == ':') dot(1, 0), dot(3, 0);
        }
        x += lcd.textWidth(one);
        i = next;
    }
    lcd.setTextSize(1);
    lcd.setFont(font);
}

// La ligne qui ondule, redessinee hors ecran pour ne pas clignoter
void waveTitle(const char* title, int y) {
    buffered(0, y - 5, 240, 36, [&]() {
        gfx().fillRect(0, y - 5 + dy(), 240, 36, BLACK);
        pixelText(gfx(), T(title), y, 2, accent, true);
    });
}

// Verifie le code pendant que « Verification... » ondule. Le calcul de la cle prend un moment : il part sur
// l'autre coeur, l'ecran reste a celui-ci
bool checkPin(const String& pin) {
    struct Job {
        const String* pin;
        std::atomic<bool> done;
        bool ok;
    } job{&pin, {false}, false};
    const auto work = [](void* self) {
        Job& task = *static_cast<Job*>(self);
        task.ok = unlock(*task.pin);
        task.done = true;
        vTaskDelete(nullptr);
    };
    M5Cardputer.Display.fillScreen(BLACK);
    if (xTaskCreatePinnedToCore(work, "pin", 12288, &job, 1, nullptr, 0) != pdPASS) {
        waveTitle(N_("Checking..."), 55);
        return unlock(pin);
    }
    const uint32_t start = millis();
    while (!job.done || millis() - start < 700) {  // le temps de voir la vague
        waveTitle(N_("Checking..."), 55);
        delay(40);
    }
    return job.ok;
}

// Deux notes de clochette (mi puis la), calculees au moment de la jouer
constexpr uint32_t BELL_RATE = 16000;
constexpr int BELL_SAMPLES = BELL_RATE * 84 / 100;

std::unique_ptr<int16_t[]> ringBell() {
    std::unique_ptr<int16_t[]> sound(new (std::nothrow) int16_t[BELL_SAMPLES]);
    if (!sound) return sound;
    static const float PARTIALS[][3] = {{1, 1.0f, 1}, {2.76f, 0.45f, 1.8f}, {5.4f, 0.2f, 3}};  // rang, force, amortissement
    for (int i = 0; i < BELL_SAMPLES; i++) {
        float value = 0;
        for (int note = 0; note < 2; note++) {
            const float t = float(i) / BELL_RATE - note * 0.14f;
            if (t < 0 || t > 0.7f) continue;
            const float frequency = note ? 1760.0f : 1319.0f, attack = min(t / 0.003f, 1.0f);
            for (const auto& partial : PARTIALS) {
                value += attack * partial[1] * sinf(6.2831853f * frequency * partial[0] * t) * expf(-7 * partial[2] * t);
            }
        }
        sound[i] = int16_t(constrain(value * 7700, -32000.0f, 32000.0f));
    }
    M5Cardputer.Speaker.playRaw(sound.get(), BELL_SAMPLES, BELL_RATE, false);
    return sound;
}

bool testSaved() {
    auto& lcd = M5Cardputer.Display;
    std::unique_ptr<int16_t[]> bell;  // gardee tant qu'elle sonne
    const char* title = N_("Searching...");
    bool ok = false;  // connecte : "OK" fixe remplace le titre, seule info a l'ecran
    constexpr int Y = 55;  // toujours au milieu : une seule info par ecran
    uint32_t drawn = 0;
    auto animate = [&]() {
        if (ok || millis() - drawn < 50) return;
        drawn = millis();
        waveTitle(title, Y);
    };
    auto draw = [&]() {
        lcd.fillScreen(BLACK);
        if (ok) bigLine("OK", Y, GREEN);
        else waveTitle(title, Y);
    };
    draw();

    bool connected = connectSaved(
        [&](const String&, Attempt attempt) {
            if (attempt == Attempt::Testing) {
                title = N_("Connecting...");
                ok = false;
            }
            // Une fois connecte : "OK", sans le nom du reseau
            if (attempt == Attempt::Ok) ok = true;
            draw();
            if (attempt == Attempt::Ok) bell = ringBell();  // au moment ou "OK" apparait
        },
        [&]() {  // appele sans cesse pendant l'attente : c'est lui qui fait onduler
            animate();
            const Keys keys = readKeys();
            return keys.del || keys.esc;
        });
    if (ok) delay(1000);
    while (bell && M5Cardputer.Speaker.isPlaying()) delay(10);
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

void bufferedScreen(const std::function<void()>& draw) {
    if (target) {
        draw();
        return;
    }
    int band = 135;  // rien ne tient : un seul dessin, direct
    for (int rows : {135, 68, 45, 27, 17}) {  // la plus haute qui tient, avec la marge de buffered()
        if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= size_t(240) * rows * 2 + SPARE + 1000) {
            band = rows;
            break;
        }
    }
    for (int top = 0; top < 135; top += band) buffered(0, top, 240, min(band, 135 - top), draw);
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

namespace {
Keys injected;
bool waiting = false;
bool heldCtrl = false, heldSpace = false;
}  // namespace

void inject(const Keys& keys) {
    injected = keys;
    waiting = true;
}

void injectHold(bool ctrl, bool space) {
    heldCtrl = ctrl;
    heldSpace = space;
}

bool escInjected() { return waiting && injected.esc; }

Keys readKeys() {
    static std::vector<Point2D_t> previous;
    if (idling) idling();
    if (everywhere) everywhere();
    if (waiting) {
        waiting = false;
        escapeSeen = escapeSeen || injected.esc;
        return injected;
    }
    M5Cardputer.update();
    auto& keyboard = M5Cardputer.Keyboard;
    // Pilotage des captures : une appli qui lit keysState() directement (reflex.cpp...) voit aussi ces
    // touches-la, tenues depuis le dernier "ZAB HOLD" (sans effet : jamais mises a vrai hors capture)
    keyboard.keysState().ctrl = keyboard.keysState().ctrl || heldCtrl;
    keyboard.keysState().space = keyboard.keysState().space || heldSpace;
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
        const bool fn = keyboard.keysState().fn;
        if ((code == KEY_LEFT_SHIFT && fn) || (code == KEY_FN && keyboard.keysState().shift)) {
            if (std::find(pressed.word.begin(), pressed.word.end(), HELP_KEY) == pressed.word.end()) {
                pressed.word.push_back(HELP_KEY);
            }
        } else if (code == KEY_OPT && fn) {
            pressed.word.push_back(OPTIONS_KEY);
        } else if (code == KEY_OPT) {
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
            if (fn && fnFilter && fnFilter(char(code))) continue;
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
void setFnFilter(bool (*filter)(char code)) { fnFilter = filter; }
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
                show(title, "", "");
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
        if (checkPin(pin)) return true;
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
            if (!checkPin(pin)) {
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
        if (checkPin(current)) break;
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

void waveLine(const String& text, int y, uint16_t ink) {
    buffered(0, y - 5, 240, 36, [&]() {
        gfx().fillRect(0, y - 5 + dy(), 240, 36, BLACK);
        pixelText(gfx(), text, y, 2, ink, true);
    });
}

void bigLine(const String& text, int y, uint16_t ink) {
    buffered(0, y - 5, 240, 36, [&]() {
        gfx().fillRect(0, y - 5 + dy(), 240, 36, BLACK);
        pixelText(gfx(), text, y, 3, ink, false);
    });
}

}  // namespace CardputerWifi
