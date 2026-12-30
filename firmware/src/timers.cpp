// Chronometre, compte a rebours et Pomodoro : memes chiffres en pixels, et les
// deux derniers partagent le decompte et la sonnerie.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <vector>

#include "apps.h"
#include "i18n.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

// ---------------------------------------------------------------- chronometre

// Temps ecoule, a travers les pauses
struct Clock {
    bool running = false;
    uint32_t since = 0, stored = 0;  // ms

    uint32_t elapsed() const { return stored + (running ? millis() - since : 0); }
    void toggle() {
        if (running) stored = elapsed();
        else since = millis();
        running = !running;
    }
    void restart() {
        stored = 0;
        since = millis();
    }
    void reset() {
        running = false;
        stored = 0;
    }
};

constexpr int MAX_LAPS = 99;
constexpr int LIST_ROWS = 6, LIST_PITCH = 15;  // deux temps par ligne

// Au-dela d'une heure, les heures remplacent les centiemes a l'ecran
constexpr uint32_t HOUR_MS = 3600000;

String precise(uint32_t ms) {
    char text[16];
    if (ms < HOUR_MS) {
        snprintf(text, sizeof(text), "%02u:%02u.%02u", unsigned(ms / 60000),
                 unsigned(ms / 1000 % 60), unsigned(ms / 10 % 100));
        return text;
    }
    snprintf(text, sizeof(text), ".%02u", unsigned(ms / 10 % 100));
    return hms(ms / 1000) + text;
}

String lapLabel(const std::vector<uint32_t>& laps, int index) {
    return String(index + 1) + " : " + precise(laps[index]);
}

int lapRows(const std::vector<uint32_t>& laps) { return (laps.size() + 1) / 2; }

// Tous les temps, dans l'ordre : 1 et 2 sur la premiere ligne, etc.
void drawList(const std::vector<uint32_t>& laps, int first) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, y, 240, 135, BLACK);
        lcd.setTextColor(color());
        lcd.drawString(tr("TIMES"), 8, 2 + y);
        drawWifiIcon();
        lcd.drawFastHLine(0, 20 + y, 240, DIM);
        lcd.setTextColor(WHITE);
        const int count = laps.size();
        if (!count) {
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString(tr("No time yet"), 120, 60 + y);
        }
        for (int i = first * 2; i < count && i < (first + LIST_ROWS) * 2; i++) {
            lcd.drawString(lapLabel(laps, i), i % 2 ? 124 : 4, 23 + y + (i / 2 - first) * LIST_PITCH);
        }
        lcd.setTextColor(color());
        if (first > 0) lcd.drawString("^", 190, 2 + y);
        if (first + LIST_ROWS < lapRows(laps)) lcd.drawString("v", 202, 2 + y);
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr("Del : Back"), 8, 119 + y);
        lcd.drawRightString(tr("H : Help"), 232, 119 + y);
    });
}

void stopwatchHelp() {
    static const char* const LINES[] = {
        "Enter : Start / Stop",
        "Space : Save and restart",
        "L : All times",
        "Up / Down : Scroll the list",
        "Del : Reset all / Back",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

// ---------------------------------------------------------------- sonnerie

// "bibibibip" trois fois, sans bloquer l'ecran ni le clavier
struct Alarm {
    static constexpr int GROUPS = 3, BEEPS = 4;
    static constexpr uint32_t STEP = 130, GROUP = 1200;  // ms
    bool active = false;
    uint32_t since = 0;
    int next = 0;  // prochain bip

    void start() {
        active = true;
        since = millis();
        next = 0;
        M5Cardputer.Speaker.setVolume(max(volume, 60) * 255 / 100);  // audible
    }
    void stop() {
        if (!active) return;
        active = false;
        M5Cardputer.Speaker.stop();
        applySettings();
    }
    void loop() {
        if (!active) return;
        const uint32_t at = millis() - since;
        if (next >= GROUPS * BEEPS) {
            if (at > (GROUPS - 1) * GROUP + BEEPS * STEP + 200) stop();
            return;
        }
        if (at >= next / BEEPS * GROUP + next % BEEPS * STEP) {
            // Le dernier bip de chaque groupe est plus long
            M5Cardputer.Speaker.tone(2300, next % BEEPS == BEEPS - 1 ? 180 : 70);
            next++;
        }
    }
};

// ---------------------------------------------------------------- decompte

constexpr int PRESETS[] = {50, 25, 10, 5};  // minutes, touches 1 a 4
constexpr int DIGITS_TOP = 42;

// HH:MM:SS <-> chiffres ; les dizaines de minutes et de secondes vont jusqu'a 5
constexpr uint32_t WEIGHTS[] = {36000, 3600, 600, 60, 10, 1};
constexpr int LIMITS[] = {10, 10, 6, 10, 6, 10};

uint32_t stepDigit(uint32_t seconds, int cursor, int step) {
    const int value = seconds / WEIGHTS[cursor] % LIMITS[cursor];
    const int next = (value + step + LIMITS[cursor]) % LIMITS[cursor];
    return seconds + (next - value) * int(WEIGHTS[cursor]);
}

void countdownHelp(bool pomodoro) {
    static const char* const COUNTDOWN[] = {
        "Left / Right : Pick a digit",
        "Up / Down : Change it",
        "Enter : Start / Pause",
        "Del : Reset (twice : zero)",
        "Any key stops the alarm",
        "Esc : Return to menu",
    };
    static const char* const POMODORO[] = {
        "1 : 50 min",
        "2 : 25 min",
        "3 : 10 min",
        "4 : 5 min",
        "(when stopped or paused)",
        "Enter : Start / Pause",
        "Del : Reset",
        "Any key stops the alarm",
        "Esc : Return to menu",
    };
    if (pomodoro) drawHelp(POMODORO, sizeof(POMODORO) / sizeof(POMODORO[0]), 0);
    else drawHelp(COUNTDOWN, sizeof(COUNTDOWN) / sizeof(COUNTDOWN[0]), 0);
}

void runDown(bool pomodoro) {
    openApp();
    const char* title = pomodoro ? N_("POMODORO") : N_("COUNTDOWN");
    const char* key = pomodoro ? "pomodoro" : "countdown";
    uint32_t length = pomodoro ? constrain(Config::getInt(key, 25), 1, 99) * 60
                               : constrain(Config::getInt(key, 300), 0, 359999);
    Clock clock;
    Alarm alarm;
    bool help = false, redraw = true, finished = false;
    int cursor = 3;  // unites des minutes
    uint32_t shown = UINT32_MAX;
    bool shownLit = true;

    while (true) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        for (char c : keys.word) {
            if (isEscape(c)) {
                alarm.stop();
                if (!pomodoro) Config::set(key, int(length));
                return;
            }
        }
        // Une touche apres la fin ne fait qu'arreter la sonnerie et rearmer
        if (finished && (keys.enter || keys.del || !keys.word.empty())) {
            alarm.stop();
            finished = false;
            clock.reset();
            redraw = true;
            keys = CardputerWifi::Keys();
        }
        const bool idle = !clock.running && clock.stored == 0;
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
            if (keys.enter && length > 0) {
                if (!clock.running && !pomodoro && idle) Config::set(key, int(length));
                clock.toggle();
                redraw = true;
            }
            if (keys.del) {
                if (idle && !pomodoro) length = 0;
                clock.reset();
                redraw = true;
            }
            for (char c : keys.word) {
                if (c == 'h' || c == 'H') {
                    help = true;
                    countdownHelp(pomodoro);
                    break;
                }
                if (pomodoro) {
                    if (c >= '1' && c <= '4' && !clock.running) {
                        const int minutes = PRESETS[c - '1'];
                        length = minutes * 60;
                        clock.reset();
                        Config::set(key, minutes);
                        redraw = true;
                    }
                } else if (!clock.running && clock.stored == 0) {
                    // Reglage a l'arret seulement
                    if (c == ',') cursor = (cursor + 5) % 6;
                    else if (c == '/') cursor = (cursor + 1) % 6;
                    else if (c == ';') length = stepDigit(length, cursor, 1);
                    else if (c == '.') length = stepDigit(length, cursor, -1);
                    else continue;
                    redraw = true;
                }
            }
        }

        if (clock.running && clock.elapsed() >= length * 1000) {
            clock.reset();
            finished = true;
            CardputerWifi::wakeScreen();
            alarm.start();
            if (help) {
                help = false;
                M5Cardputer.Display.fillScreen(BLACK);
            }
            redraw = true;
        }
        alarm.loop();

        if (!help) {
            const uint32_t left = finished ? 0 : length - min(length, clock.elapsed() / 1000);
            const bool lit = !finished || millis() / 400 % 2 == 0;
            if (redraw) {
                const bool started = clock.running || clock.stored;
                drawHeader(title, finished         ? "Time is up"
                                  : clock.running  ? "Running"
                                  : started        ? "Paused"
                                                   : "Ready");
                drawFooter("Enter : Start / Pause");
                if (pomodoro) {
                    // Sur leur propre ligne : en bas, elles toucheraient l'aide
                    auto& lcd = M5Cardputer.Display;
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString("1 : 50    2 : 25    3 : 10    4 : 5", 120, 98);
                }
            }
            if (redraw || left != shown || lit != shownLit) {
                const bool editing = !pomodoro && !finished && !clock.running && !clock.stored;
                // Le Pomodoro reste sous l'heure : minutes et secondes seulement
                drawTime(DIGITS_TOP, DIGITS_H + 6, pomodoro ? hms(left).substring(3) : hms(left), editing ? cursor : -1, lit);
                shown = left;
                shownLit = lit;
            }
            redraw = false;
        }
        delay(5);
    }
}

}  // namespace

void runStopwatch() {
    openApp();
    Clock clock;
    std::vector<uint32_t> laps;
    bool help = false, list = false, redraw = true;
    int first = 0;  // premiere ligne affichee de la liste
    uint32_t shown = UINT32_MAX, drawn = 0;  // centiemes affiches, et quand

    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        for (char c : keys.word) {
            if (isEscape(c)) return;
        }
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
            if (keys.enter && !list) {
                clock.toggle();
                redraw = true;
            }
            if (keys.del) {
                if (list) {
                    list = false;
                    M5Cardputer.Display.fillScreen(BLACK);
                } else {
                    clock.reset();
                    laps.clear();
                }
                redraw = true;
            }
            for (char c : keys.word) {
                if (c == 'h' || c == 'H') {
                    help = true;
                    stopwatchHelp();
                    break;
                }
                if (c == 'l' || c == 'L') {
                    list = !list;
                    first = 0;
                    M5Cardputer.Display.fillScreen(BLACK);
                } else if (list && c == ';') {
                    first = max(0, first - 1);
                } else if (list && c == '.') {
                    first = max(0, min(first + 1, lapRows(laps) - LIST_ROWS));
                } else if (!list && c == ' ' && clock.elapsed() > 0) {
                    if (laps.size() >= MAX_LAPS) laps.erase(laps.begin());
                    laps.push_back(clock.elapsed());
                    clock.restart();  // le temps suivant repart de zero
                } else {
                    continue;
                }
                redraw = true;
            }
        }

        if (!help && list) {
            if (redraw) drawList(laps, first);
            redraw = false;
        } else if (!help) {
            const uint32_t elapsed = clock.elapsed(), hundredths = elapsed / 10;
            if (redraw) {
                drawHeader("STOPWATCH", clock.running  ? "Running"
                                        : clock.stored ? "Stopped"
                                                       : "Ready");
                // En bas, le dernier temps enregistre
                drawFooter(laps.empty() ? String() : lapLabel(laps, laps.size() - 1));
            }
            if (redraw || (hundredths != shown && millis() - drawn >= 30)) {
                // Au centre de l'ecran
                drawTime((135 - DIGITS_H) / 2, DIGITS_H,
                         elapsed < HOUR_MS ? precise(elapsed) : hms(elapsed / 1000), -1, true);
                shown = hundredths;
                drawn = millis();
            }
            redraw = false;
        }
        delay(5);
    }
}

void runCountdown() { runDown(false); }
void runPomodoro() { runDown(true); }
