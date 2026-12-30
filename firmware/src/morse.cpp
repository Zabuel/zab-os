// Morse : le message tape est joue en son, en lumiere a l'ecran et sur la LED RGB
// du Cardputer.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <vector>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr size_t MAX_TEXT = 100;
constexpr int TONE_HZ = 700;
constexpr int MIN_WPM = 5, MAX_WPM = 30, DEFAULT_WPM = 8;
constexpr int LED_PIN = 21;  // WS2812 du StampS3
constexpr int LAMP_R = 22, LAMP_X = 240 - 10 - LAMP_R, LAMP_Y = 135 / 2;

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

String codeText(const String& text) {
    String out;
    for (char c : text) {
        if (c == ' ') out += "/ ";
        else if (*codeOf(c)) out += String(codeOf(c)) + " ";
    }
    return out;
}

// Un temps allume ou eteint, en unites (un point = 1)
struct Step {
    bool on;
    uint8_t units;
    uint8_t index;  // caractere du message
};

std::vector<Step> sequence(const String& text) {
    std::vector<Step> steps;
    for (size_t i = 0; i < text.length(); i++) {
        const char* code = codeOf(text[i]);
        if (text[i] == ' ') {
            // 7 unites entre deux mots, dont les 3 deja posees apres la lettre
            if (!steps.empty()) steps.push_back({false, 4, uint8_t(i)});
            continue;
        }
        for (const char* mark = code; *mark; mark++) {
            steps.push_back({true, uint8_t(*mark == '-' ? 3 : 1), uint8_t(i)});
            steps.push_back({false, uint8_t(mark[1] ? 1 : 3), uint8_t(i)});
        }
    }
    return steps;
}

struct Options {
    int wpm;
    bool sound, loop, led;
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

void drawEditor(const String& text, const Options& options) {
    drawHeader("MORSE", String(options.wpm) + " wpm");
    CardputerWifi::buffered(0, 21, 240, 97, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(0, 21 + y, 240, 97, BLACK);
        // La fin du message et de son code restent visibles
        String typed = text + "_";
        while (g.textWidth(typed) > 224) typed.remove(0, 1);
        g.setTextColor(WHITE);
        g.drawString(typed, 8, 26 + y);
        String code = codeText(text);
        g.setFont(&fonts::AsciiFont8x16);
        for (int line = 2; line >= 0; line--) {
            const int length = code.length();
            const int start = max(0, length - (line + 1) * 28), end = length - line * 28;
            if (end > 0) {
                g.setTextColor(color());
                g.drawString(code.substring(start, end), 8, 48 + (2 - line) * 16 + y);
            }
        }
        g.setFont(&Fonts::small);
        g.setTextColor(DARKGREY);
        g.drawString(String(tr("Sound")) + " : " + tr(options.sound ? N_("on") : N_("off")) + "  " + tr("Loop") + " : " +
                         tr(options.loop ? N_("on") : N_("off")) + "  LED : " + tr(options.led ? N_("on") : N_("off")),
                     8, 99 + y);
    });
    drawFooter("Enter : Play");
}

// Le caractere en cours et son code ; la lampe est dessinee a part
void drawPlaying(const String& text, int index) {
    CardputerWifi::buffered(0, 21, 240, 97, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(0, 21 + y, 240, 97, BLACK);
        const int first = max(0, index - 14);
        const String shown = text.substring(first, first + 28);
        g.setFont(&fonts::AsciiFont8x16);
        g.setTextColor(DARKGREY);
        g.drawString(shown, 8, 24 + y);
        g.fillRect(8 + (index - first) * 8, 40 + y, 8, 2, color());
        g.setFont(&Fonts::bold24);
        g.setTextColor(WHITE);
        g.drawCentreString(String(char(toupper((unsigned char)text[index]))), 48, 56 + y);
        int x = 92;
        for (const char* mark = codeOf(text[index]); *mark; mark++) {
            const int width = *mark == '-' ? 24 : 9;
            g.fillRoundRect(x, 100 + y, width, 9, 4, color());
            x += width + 5;
        }
        g.setFont(&Fonts::small);
    });
    drawFooter("Del : Stop");
}

void drawLamp(bool on) {
    M5Cardputer.Display.fillCircle(LAMP_X, LAMP_Y, LAMP_R, on ? color() : 0x18E3);
}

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
        "Fn + C : Clear",
        "Fn + H : Close",
        "Esc : Menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi() {
    String text = Config::getString("morse", "SOS");
    Options options{constrain(Config::getInt("morseSpeed", DEFAULT_WPM), MIN_WPM, MAX_WPM), true, true, true};
    std::vector<Step> steps;
    size_t at = 0;
    uint32_t next = 0;
    int shown = -1;
    bool playing = false, help = false, redraw = true;

    auto stop = [&]() {
        playing = false;
        M5Cardputer.Speaker.stop();
        setLed(false);
        powerLed(false);
        redraw = true;
    };

    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) break;

        if (help) {
            for (char c : keys.word) scrollHelp(c);
            bool close = keys.del;
            for (char c : keys.word) close = close || c == 'h' || c == 'H';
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
                    } else {
                        options.wpm = constrain(options.wpm + (c == '/' ? 1 : -1), MIN_WPM, MAX_WPM);
                    }
                } else if (!fn || arrow) {
                    if (!playing && text.length() < MAX_TEXT && (c == ' ' || *codeOf(c))) {
                        text += c;
                        redraw = true;
                    }
                    continue;
                } else if (c == 'h' || c == 'H') {
                    stop();
                    help = true;
                    drawHelpScreen();
                    break;
                } else if (c == 's' || c == 'S') {
                    options.sound = !options.sound;
                } else if (c == 'l' || c == 'L') {
                    options.loop = !options.loop;
                } else if (c == 'g' || c == 'G') {
                    options.led = !options.led;
                    setLed(false);
                    powerLed(playing && options.led);
                } else if ((c == 'c' || c == 'C') && !playing) {
                    text = "";
                }
                if (!playing) redraw = true;
            }
            if (keys.enter && !playing) {
                steps = sequence(text);
                if (!steps.empty()) {
                    Config::set("morse", text);
                    playing = true;
                    powerLed(options.led);
                    at = 0;
                    shown = -1;
                    next = millis() + 300;
                    M5Cardputer.Display.fillRect(0, 21, 240, 97, BLACK);
                }
            }
        }

        if (playing && int32_t(millis() - next) >= 0) {
            if (at >= steps.size()) {
                if (options.loop) {
                    at = 0;
                    next = millis() + 7 * 1200 / options.wpm;
                } else {
                    stop();
                }
            } else {
                const Step& step = steps[at++];
                const uint32_t duration = step.units * 1200UL / options.wpm;
                next = millis() + duration;
                if (step.on && options.sound) M5Cardputer.Speaker.tone(TONE_HZ, duration);
                if (options.led) setLed(step.on);
                if (step.index != shown && step.on) {
                    shown = step.index;
                    drawPlaying(text, shown);
                }
                drawLamp(step.on);
            }
        }
        if (redraw && !playing && !help) {
            redraw = false;
            drawEditor(text, options);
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
