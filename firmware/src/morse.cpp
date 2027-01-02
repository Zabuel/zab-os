// Morse : le message tape est joue en son, en lumiere a l'ecran et sur la LED RGB
// du Cardputer.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <math.h>
#include <vector>

#include "apps.h"
#include "config.h"
#include "pixelfont.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr size_t MAX_TEXT = 100;
constexpr int TONE_HZ = 700;
constexpr int MIN_WPM = 5, MAX_WPM = 30, DEFAULT_WPM = 8;
constexpr int LED_PIN = 21;  // WS2812 du StampS3
// Le ruban : un point fait une unite, qui passe au repere quand on l'entend
constexpr int UNIT = 12, MARKER = 72, BAND_Y = 24, BAND_H = 90, SYMBOL_Y = 66, SYMBOL_H = 22;

const char* codeOf(char c) {
    static const char* const LETTERS[] = {
        ".-",   "-...", "-.-.", "-..",  ".",    "..-.", "--.",  "....", "..",
        ".---", "-.-",  ".-..", "--",   "-.",   "---",  ".--.", "--.-", ".-.",
        "...",  "-",    "..-",  "...-", ".--",  "-..-", "-.--", "--..",
    };
    static const char* const DIGITS[] = {"-----", ".----", "..---", "...--", "....-",
                                         ".....", "-....", "--...", "---..", "----."};
    if (isalpha((unsigned char)c)) return LETTERS[toupper((unsigned char)c) - 'A'];
    if (isdigit((unsigned char)c)) return DIGITS[c - '0'];
    static const char SIGNS[] = ".,?'!/()&:;=+-_\"$@";
    static const char* const CODES[] = {
        ".-.-.-", "--..--", "..--..", ".----.", "-.-.--", "-..-.",  "-.--.",  "-.--.-", ".-...",
        "---...", "-.-.-.", "-...-",  ".-.-.",  "-....-", "..--.-", ".-..-.", "...-..-", ".--.-.",
    };
    const char* found = c ? strchr(SIGNS, c) : nullptr;
    return found ? CODES[found - SIGNS] : "";
}

// Un symbole sur le ruban, place et duree en unites (un point = 1)
struct Mark {
    int start, units;
    uint8_t index;  // caractere du message
};

struct Tape {
    std::vector<Mark> marks;
    int length = 0;  // avec le silence de 7 unites avant de recommencer
};

Tape tapeOf(const String& text) {
    Tape tape;
    int at = 0;
    for (size_t i = 0; i < text.length(); i++) {
        if (text[i] == ' ') {
            if (at) at += 4;  // 7 unites entre deux mots, dont les 3 deja posees
            continue;
        }
        for (const char* mark = codeOf(text[i]); *mark; mark++) {
            const int units = *mark == '-' ? 3 : 1;
            tape.marks.push_back({at, units, uint8_t(i)});
            at += units + (mark[1] ? 1 : 3);
        }
    }
    tape.length = at + 4;
    return tape;
}

struct Options {
    int wpm;
    bool sound, loop, led;
    bool flash;  // mode 2 : tout l'ecran passe du noir au blanc, a la place du ruban
};

// La LED est alimentee par la broche du retroeclairage : hachee en dessous de
// 100 %, elle perd sa couleur. L'ecran est donc au maximum quand elle sert.
void powerLed(bool used) {
    auto& lcd = M5Cardputer.Display;
    if (lcd.getBrightness()) lcd.setBrightness(used ? 255 : brightness * 255 / 100);  // 0 : ecran eteint
}

// Couleur de zab-os, sans eblouir
void setLed(bool on) {
    const uint16_t c = color();
    const int r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    neopixelWrite(LED_PIN, on ? r / 4 : 0, on ? g / 4 : 0, on ? b / 4 : 0);
}

// La police en gros pixels n'a que les lettres et les chiffres : les signes prennent celle de l'ecran
template <class G>
void bigChar(G& g, char c, int x, int y, int size, uint16_t ink) {
    if (isalnum((unsigned char)c)) {
        Pixels::letter(g, c, x, y, size, ink);
    } else {
        g.setFont(&Fonts::bold24);
        g.setTextColor(ink);
        g.drawString(String(c), x, y);
        g.setFont(&Fonts::small);
    }
}

// Un point ou un trait, coins rentres d'un pixel pour garder l'allure du pixel art
template <class G>
void block(G& g, int x, int y, int w, uint16_t ink) {
    g.fillRect(x + 2, y, w - 4, SYMBOL_H, ink);
    g.fillRect(x, y + 2, w, SYMBOL_H - 4, ink);
    g.fillRect(x + 3, y + 3, w - 8, 3, WHITE);
}

// Le ruban a la position "at" (en unites) : ce qui est au repere est entendu
void drawBand(const String& text, const Tape& tape, float at, bool loop, const String& note, bool playing = true, bool looped = false) {
    CardputerWifi::buffered(0, BAND_Y, 240, BAND_H, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(0, BAND_Y + y, 240, BAND_H, BLACK);
        const uint16_t tint = color();
        // Les perforations defilent avec le ruban
        const int shift = int(lroundf(at * UNIT)) % 16;
        for (int x = -((shift + 16) % 16); x < 240; x += 16) {
            g.fillRect(x, SYMBOL_Y - 10 + y, 6, 3, DIM);
            g.fillRect(x, SYMBOL_Y + SYMBOL_H + 7 + y, 6, 3, DIM);
        }
        int current = -1;
        for (int turn = looped ? -1 : 0; turn <= (loop && tape.length ? 2 : 0); turn++) {
            for (const Mark& mark : tape.marks) {
                const float start = mark.start + float(turn) * tape.length;
                const int x = MARKER + int(lroundf((start - at) * UNIT)), w = mark.units * UNIT;
                if (playing && at >= start - 1 && at < start + mark.units + 1) current = mark.index;
                if (x >= 240 || x + w <= 0) continue;
                const bool heard = playing && at >= start && at < start + mark.units;
                const bool past = playing && at >= start + mark.units;
                block(g, x + 1, SYMBOL_Y + y, w - 2, heard ? WHITE : past ? DIM : tint);
            }
        }
        // Le repere, pendant l'envoi
        if (playing) g.fillTriangle(MARKER - 5, SYMBOL_Y - 19 + y, MARKER + 5, SYMBOL_Y - 19 + y, MARKER, SYMBOL_Y - 13 + y, WHITE);
        if (playing) g.fillTriangle(MARKER - 5, SYMBOL_Y + SYMBOL_H + 17 + y, MARKER + 5, SYMBOL_Y + SYMBOL_H + 17 + y, MARKER,
                       SYMBOL_Y + SYMBOL_H + 11 + y, WHITE);
        if (current >= 0) bigChar(g, text[current], 8, BAND_Y + 2 + y, 3, WHITE);
        if (note.length()) {
            g.setTextColor(tint);
            g.drawRightString(note, 232, BAND_Y + 2 + y);
        }
    });
}

// Le message, sur la toute derniere ligne ; "index" est surligne pendant l'envoi
void drawText(const String& text, int index) {
    CardputerWifi::buffered(0, 117, 240, 18, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(0, 117 + y, 240, 18, BLACK);
        int first = 0;
        if (index < 0) {
            while (g.textWidth(text.substring(first) + "_") > 224) first++;
        } else {
            while (first < index && g.textWidth(text.substring(first, index + 1)) > 112) first++;
        }
        int x = 8;
        for (int i = first; i < int(text.length()) && x < 228; i++) {
            const String one = text.substring(i, i + 1);
            const int w = g.textWidth(one);
            if (i == index) g.fillRect(x - 1, 118 + y, w + 2, 16, color());
            g.setTextColor(i == index ? BLACK : WHITE);
            g.drawString(one, x, 118 + y);
            x += w;
        }
        if (index < 0) {
            g.setTextColor(color());
            g.drawString("_", x, 118 + y);
        }
    });
}

void drawHeading(const Options& options) { drawHeader("MORSE", String(options.wpm) + " wpm"); }

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Type the message",
        "Enter : Play",
        "Del : Stop / Erase",
        "Up / Down : Volume",
        "Left / Right : Speed",
        "Fn + ; . , / : Type these signs",
        "Fn + S : Sound",
        "Fn + L : Loop",
        "Fn + G : LED",
        "Fn + M : Flash screen",
        "Fn + C : Clear",
        "Fn + Aa : Close",
        "Esc : Menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi() {
    String text = Config::getString("morse", "SOS");
    Options options{constrain(Config::getInt("morseSpeed", DEFAULT_WPM), MIN_WPM, MAX_WPM), true, true, true,
                    Config::getInt("morseFlash", 0) != 0};
    Tape tape = tapeOf(text);
    float at = 0;  // position sur le ruban, en unites
    uint32_t moved = 0, drawn = 0, noted = 0;
    String note;  // reglage change, rappele un instant
    int beeped = -1, shown = -2;
    bool looped = false;  // le ruban a deja fait un tour
    bool playing = false, help = false, redraw = true, lit = false;

    // Le signal : la LED s'allume ; en mode flash, tout l'ecran passe aussi au blanc
    auto light = [&](bool on) {
        if (on == lit) return;
        lit = on;
        if (options.flash) M5Cardputer.Display.fillScreen(on ? WHITE : BLACK);  // le ruban, lui, ne change pas
        if (options.led) setLed(on);
    };
    auto stop = [&]() {
        light(false);
        playing = false;
        M5Cardputer.Speaker.stop();
        setLed(false);
        powerLed(false);
        redraw = true;
    };
    auto say = [&](const char* what, bool on) {
        note = String(tr(what)) + " : " + tr(on ? N_("on") : N_("off"));
        noted = millis();
    };

    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) break;

        if (help) {
            for (char c : keys.word) scrollHelp(c);
            bool close = keys.del;
            for (char c : keys.word) close = close || c == CardputerWifi::HELP_KEY;
            if (close) {
                help = false;
                redraw = true;
                M5Cardputer.Display.fillScreen(BLACK);
            }
        } else {
            if (keys.del) {
                if (playing) {
                    stop();
                } else if (text.length()) {
                    text.remove(text.length() - 1);
                    redraw = true;
                }
            }
            for (char c : keys.word) {
                const bool arrow = c && strchr(";.,/", c);
                if (arrow && !fn) {  // les fleches, sans Fn
                    if (c == ';' || c == '.') {
                        volume = constrain(volume + (c == ';' ? 10 : -10), 0, 100);
                        applySettings();
                        if (playing && (options.led || options.flash)) powerLed(true);
                        note = String(tr("VOL")) + " : " + String(volume);
                        noted = millis();
                    } else {
                        options.wpm = constrain(options.wpm + (c == '/' ? 1 : -1), MIN_WPM, MAX_WPM);
                        if (!playing || !options.flash) drawHeading(options);
                    }
                } else if (!fn || arrow) {
                    if (!playing && text.length() < MAX_TEXT && (c == ' ' || *codeOf(c))) {
                        text += c;
                        redraw = true;
                    }
                } else if (c == CardputerWifi::HELP_KEY) {
                    stop();
                    help = true;
                    drawHelpScreen();
                    break;
                } else if (c == 's' || c == 'S') {
                    options.sound = !options.sound;
                    say(N_("Sound"), options.sound);
                } else if (c == 'l' || c == 'L') {
                    options.loop = !options.loop;
                    say(N_("Loop"), options.loop);
                } else if (c == 'g' || c == 'G') {
                    light(false);
                    options.led = !options.led;
                    setLed(false);
                    powerLed(playing && (options.led || options.flash));
                    say("LED", options.led);
                } else if (c == 'm' || c == 'M') {
                    stop();
                    options.flash = !options.flash;
                    Config::set("morseFlash", options.flash);
                    say(N_("Flash screen"), options.flash);
                } else if ((c == 'c' || c == 'C') && !playing) {
                    text = "";
                    redraw = true;
                }
            }
            if (keys.enter && !playing) {
                tape = tapeOf(text);
                if (!tape.marks.empty()) {
                    Config::set("morse", text);
                    playing = true;
                    powerLed(options.led || options.flash);
                    if (options.flash) M5Cardputer.Display.fillScreen(BLACK);
                    at = -3;  // le premier symbole arrive juste
                    moved = millis();
                    beeped = -1;
                    shown = -2;
                    looped = false;
                    redraw = false;
                }
            }
        }

        if (playing) {
            const uint32_t now = millis();
            at += (now - moved) * options.wpm / 1200.0f;
            moved = now;
            if (at >= tape.length) {
                if (options.loop) {
                    at -= tape.length;
                    looped = true;
                    beeped = -1;
                } else {
                    stop();
                }
            }
        }
        if (playing) {
            int on = -1, index = -1;
            for (size_t i = 0; i < tape.marks.size(); i++) {
                const Mark& mark = tape.marks[i];
                if (at >= mark.start) index = mark.index;
                if (at >= mark.start && at < mark.start + mark.units) on = i;
            }
            if (on >= 0 && on != beeped) {
                beeped = on;
                const Mark& mark = tape.marks[on];
                if (options.sound) M5Cardputer.Speaker.tone(TONE_HZ, (mark.start + mark.units - at) * 1200 / options.wpm);
            }
            light(on >= 0);
            if (index != shown && !options.flash) {
                shown = index;
                drawText(text, index);
            }
        }
        const bool stale = note.length() && millis() - noted > 1200;
        if (stale) note = "";
        if (!help) {
            if (redraw && !playing) {
                redraw = false;
                // En tapant, le ruban montre la fin du message : le nouveau symbole entre par la droite
                tape = tapeOf(text);
                drawHeading(options);
                drawBand(text, tape, tape.length - 7 - (232 - MARKER) / float(UNIT), false, note, false);
                drawText(text, -1);
            } else if (playing && !options.flash && millis() - drawn >= 30) {
                drawn = millis();
                drawBand(text, tape, at, options.loop, note, true, looped);
            } else if (!playing && (stale || (note.length() && noted != drawn))) {
                drawn = noted;
                redraw = true;
            }
        }
        delay(2);
    }

    stop();
    Config::set("morse", text);
    Config::set("morseSpeed", options.wpm);
}

}  // namespace

void runMorse() {
    openApp();
    loopUi();
}
