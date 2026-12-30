// Accordeur chromatique avec le micro. Micro et haut-parleur partagent le bus
// audio : le haut-parleur est arrete tant que l'accordeur tourne.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <algorithm>
#include <memory>

#include "apps.h"
#include "pitch.h"
#include "player.h"

namespace {

using namespace Player;

constexpr int RATE = 16000;
constexpr int SAMPLES = 2560;        // 160 ms : une dizaine de periodes en grave
constexpr float MIN_LEVEL = 120.0f;  // en dessous : silence
constexpr float IN_TUNE = 5.0f;      // en cents (centiemes de demi-ton)
constexpr uint32_t HOLD_MS = 1500;   // la derniere note reste affichee
constexpr int LEFT = 20, CENTER = 120, RIGHT = 220;

const char* const NOTES[] = {"C", "C#", "D", "D#", "E", "F",
                             "F#", "G", "G#", "A", "A#", "B"};

struct Reading {
    int midi = -1;  // -1 : rien a afficher
    float frequency = 0;
    float cents = 0;
};

void drawFrame() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setTextColor(DARKGREY);
    lcd.drawString(tr("TUNER"), 8, 2);
    lcd.drawCentreString("A4 = 440 Hz", 130, 2);
    drawWifiIcon();
    lcd.drawFastHLine(0, 20, 240, DIM);
    lcd.drawRightString(tr("H : Help"), 232, 119);
}

void paintNote(const Reading& r) {
    auto& lcd = CardputerWifi::gfx();
    const int o = CardputerWifi::dy();
    lcd.fillRect(0, 23 + o, 240, 51, BLACK);
    lcd.setTextColor(DARKGREY);
    lcd.drawString(String(tr("Mic")) + " : +" + String(micGainDb()) + " dB", 8, 56 + o);
    if (r.midi < 0) {
        lcd.setTextColor(DARKGREY);
        lcd.drawCentreString(tr("Play a string"), 120, 40 + o);
        return;
    }
    lcd.setFont(&Fonts::bold24);
    lcd.setTextColor(fabsf(r.cents) <= IN_TUNE ? color() : uint16_t(WHITE));
    const String name = NOTES[r.midi % 12];
    lcd.drawCentreString(name, 120, 23 + o);
    const int width = lcd.textWidth(name);
    lcd.setFont(&Fonts::small);
    lcd.drawString(String(r.midi / 12 - 1), 122 + width / 2, 45 + o);
    lcd.setTextColor(DARKGREY);
    lcd.drawRightString(String(r.frequency, 1) + " Hz", 232, 40 + o);
}

void drawNote(const Reading& r) {
    CardputerWifi::buffered(0, 23, 240, 51, [&]() { paintNote(r); });
}

// Graduations et curseur ; x < 0 : pas de curseur
void paintGauge(int x) {
    auto& lcd = CardputerWifi::gfx();
    const int o = CardputerWifi::dy();
    lcd.startWrite();
    lcd.fillRect(0, 74 + o, 240, 40, BLACK);
    lcd.drawFastHLine(LEFT, 92 + o, RIGHT - LEFT + 1, DARKGREY);
    for (int cents = -50; cents <= 50; cents += 5) {
        const int height = cents == 0 ? 16 : cents % 10 == 0 ? 8 : 4;
        lcd.drawFastVLine(CENTER + cents * 2, 92 - height / 2 + o, height,
                          cents == 0 ? color() : uint16_t(DARKGREY));
    }
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString("-50", LEFT, 100 + o);
    lcd.drawCentreString("0", CENTER, 102 + o);
    lcd.drawCentreString("+50", RIGHT, 100 + o);
    if (x >= 0) {
        lcd.fillTriangle(x - 6, 74 + o, x + 6, 74 + o, x, 82 + o, color());
        lcd.fillRect(x - 1, 82 + o, 3, 18, color());
    }
    lcd.endWrite();
}

void drawGauge(int x) {
    CardputerWifi::buffered(0, 74, 240, 40, [&]() { paintGauge(x); });
}

void paintStatus(const Reading& r, float level) {
    auto& lcd = CardputerWifi::gfx();
    const int o = CardputerWifi::dy();
    lcd.fillRect(0, 116 + o, 170, 19, BLACK);
    // Niveau du micro
    const int width = min(40, int(level / 100));
    lcd.fillRect(8, 124 + o, 40, 5, DIM);
    lcd.fillRect(8, 124 + o, width, 5, color());
    if (r.midi < 0) return;
    const bool tuned = fabsf(r.cents) <= IN_TUNE;
    // Juste : un cartouche plein, lisible quelle que soit la couleur choisie
    if (tuned) {
        lcd.fillRoundRect(72, 117 + o, 80, 18, 4, color());
        lcd.setTextColor(BLACK);
        lcd.drawCentreString(tr("IN TUNE"), 112, 119 + o);
    } else {
        lcd.setTextColor(color());
        lcd.drawCentreString(tr(r.cents < 0 ? N_("TUNE UP") : N_("TUNE DOWN")), 112, 119 + o);
    }
}

void drawStatus(const Reading& r, float level) {
    CardputerWifi::buffered(0, 116, 170, 19, [&]() { paintStatus(r, level); });
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Play one string at a time",
        "Cursor on the left : tune up",
        "Cursor on the right : down",
        "IN TUNE box : in tune",
        "Up / Down : Mic gain",
        "Del : Return to tuner",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi(int16_t* samples) {
    Reading reading;
    float recent[3] = {0, 0, 0};  // pour ecarter les valeurs aberrantes
    int count = 0;
    float level = 0, cursor = CENTER;
    int shownX = -2;
    bool help = false, redraw = true;
    uint32_t heard = 0, lastFrame = 0;

    while (true) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (help) scrollHelp(c);
            if (!help && (c == ';' || c == '.')) {
                stepMicGain(c == ';');
                drawNote(reading);
            }
            if (c == 'h' || c == 'H') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            }
        }
        if (closeHelp) {
            help = false;
            redraw = true;
        }
        if (help) {
            delay(10);
            continue;
        }

        const uint32_t now = millis();
        // Un bloc enregistre : on l'analyse puis on relance le suivant
        if (!M5Cardputer.Mic.isRecording()) {
            const float frequency =
                Pitch::detect(samples, SAMPLES, RATE, MIN_LEVEL, level);
            if (frequency > 0) {
                if (now - heard > HOLD_MS) count = 0;
                heard = now;
                recent[count++ % 3] = frequency;
                float value = frequency;
                if (count >= 3) {  // mediane des trois dernieres
                    value = std::max(std::min(recent[0], recent[1]),
                                     std::min(std::max(recent[0], recent[1]), recent[2]));
                }
                const float exact = 69 + 12 * log2f(value / 440.0f);
                reading.midi = lroundf(exact);
                reading.cents = (exact - reading.midi) * 100;
                reading.frequency = value;
                drawNote(reading);
            }
            drawStatus(reading, level);
            M5Cardputer.Mic.record(samples, SAMPLES, RATE);
        }
        if (reading.midi >= 0 && now - heard > HOLD_MS) {
            reading.midi = -1;
            count = 0;
            redraw = true;
        }

        if (redraw) {
            redraw = false;
            drawFrame();
            drawNote(reading);
            drawStatus(reading, level);
            shownX = -2;
        }
        if (now - lastFrame >= 30) {
            lastFrame = now;
            const float target =
                CENTER + constrain(reading.cents, -50.0f, 50.0f) * 2;
            cursor += ((reading.midi < 0 ? CENTER : target) - cursor) * 0.3f;
            const int x = reading.midi < 0 ? -1 : int(lroundf(cursor));
            if (x != shownX) {
                shownX = x;
                drawGauge(x);
            }
        }
        delay(5);
    }
}

}  // namespace

void runTuner() {
    CardputerWifi::beginSD();  // pour la luminosite et la couleur enregistrees
    setupAudio();
    applySettings();
    std::unique_ptr<int16_t[]> samples(new (std::nothrow) int16_t[SAMPLES]);
    if (!samples) {
        CardputerWifi::showAndWait("Guitar Tuner", "Not enough memory");
        return;
    }
    memset(samples.get(), 0, SAMPLES * sizeof(int16_t));

    M5Cardputer.Speaker.end();
    if (M5Cardputer.Mic.begin()) {
        applyMicGain();
        loopUi(samples.get());
        while (M5Cardputer.Mic.isRecording()) delay(1);  // il ecrit encore
        M5Cardputer.Mic.end();
    } else {
        CardputerWifi::showAndWait("Guitar Tuner", "Microphone unavailable");
    }
    M5Cardputer.Speaker.begin();
}
