// Sonometre : niveau du micro en decibels, et les visualiseurs des lecteurs.
// Le micro n'est pas etalonne : la valeur est indicative et se regle.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifiUI.h>
#include <math.h>
#include <memory>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr uint32_t RATE = 16000;
constexpr int BLOCK = 512;  // echantillons : 32 ms
constexpr float FULL_SCALE_DB = 108;  // niveau sature, preampli a 0 dB

// Niveau efficace du bloc, sans sa composante continue
float decibels(const int16_t* samples, int offset) {
    int64_t sum = 0;
    for (int i = 0; i < BLOCK; i++) sum += samples[i];
    const float mean = float(sum) / BLOCK;
    float power = 0;
    for (int i = 0; i < BLOCK; i++) {
        const float value = samples[i] - mean;
        power += value * value;
    }
    const float rms = max(sqrtf(power / BLOCK), 1.0f);
    return 20 * log10f(rms / 32768) + FULL_SCALE_DB - micGainDb() + offset;
}

void drawLevel(float now, float low, float high) {
    CardputerWifi::buffered(0, 22, 240, 39, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 22 + y, 240, 39, BLACK);
        lcd.setFont(&Fonts::bold24);
        lcd.setTextColor(now >= 85 ? RED : now >= 70 ? AMBER : WHITE);
        lcd.drawRightString(String(int(lroundf(now))), 82, 24 + y);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(DARKGREY);
        lcd.drawString("dB", 88, 40 + y);
        lcd.setTextColor(color());
        lcd.drawString("Min : " + String(int(lroundf(low))), 150, 26 + y);
        lcd.drawString("Max : " + String(int(lroundf(high))), 150, 43 + y);
    });
}

void drawScreen(int offset) {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader("SOUND METER", offset ? String(tr("Cal")) + " : " + String(offset > 0 ? "+" : "") + String(offset) : "");
    drawFooter(String(tr("Mic")) + " : +" + String(micGainDb()) + " dB");
    clearMiddle();
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Indicative, not calibrated",
        "Up / Down : Mic gain",
        "Left / Right : Calibrate",
        "R : Reset Min and Max",
        "V : Style",
        "C : Color",
        "Del : Return to the meter",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi(int16_t* samples) {
    int offset = constrain(Config::getInt("dbcal", 0), -30, 30);
    float shown = 0, low = 200, high = 0;
    bool help = false, redraw = true;
    uint32_t drawn = 0;
    int settle = 10;  // le codec met un moment a s'eveiller
    int slot = 0;     // deux blocs : le micro en remplit un pendant qu'on lit l'autre
    M5Cardputer.Mic.record(samples, BLOCK, RATE);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == 'h' || c == 'H') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
                continue;
            } else if (c == ';' || c == '.') {
                stepMicGain(c == ';');
                settle = 3;
                redraw = true;
            } else if (c == ',' || c == '/') {
                offset = constrain(offset + (c == ',' ? -1 : 1), -30, 30);
                Config::set("dbcal", offset);
                low = 200;
                high = 0;
                redraw = true;
            } else if (c == 'r' || c == 'R') {
                low = 200;
                high = 0;
            } else if (c == 'v' || c == 'V') {
                stepStyle();
            } else if (c == 'c' || c == 'C') {
                stepColor();
                redraw = true;
            }
        }
        if (closeHelp) {
            help = false;
            redraw = true;
        }

        if (M5Cardputer.Mic.isRecording() < 1) {
            const int16_t* block = samples + slot * BLOCK;
            slot ^= 1;
            M5Cardputer.Mic.record(samples + slot * BLOCK, BLOCK, RATE);
            if (settle > 0) {
                settle--;
            } else {
                const float level = decibels(block, offset);
                // Monte vite, redescend doucement : le chiffre reste lisible
                shown += (level - shown) * (level > shown ? 0.6f : 0.12f);
                low = min(low, level);
                high = max(high, level);
                feedScope(block, BLOCK, RATE);
            }
        }
        if (!help) {
            if (redraw) {
                redraw = false;
                drawScreen(offset);
                drawn = 0;
            }
            if (millis() - drawn > 60 && high > 0) {
                drawn = millis();
                drawLevel(shown, low, high);
                updateVisualizer();
            }
        }
        delay(3);
    }
}

}  // namespace

void runSoundMeter() {
    openApp();
    std::unique_ptr<int16_t[]> samples(new (std::nothrow) int16_t[2 * BLOCK]);
    if (!samples) {
        CardputerWifi::showAndWait("Sound Meter", "Not enough memory");
        return;
    }
    M5Cardputer.Speaker.end();
    if (M5Cardputer.Mic.begin()) {
        applyMicGain();
        loopUi(samples.get());
        while (M5Cardputer.Mic.isRecording()) delay(1);  // il ecrit encore
        M5Cardputer.Mic.end();
    } else {
        CardputerWifi::showAndWait("Sound Meter", "Microphone unavailable");
    }
    M5Cardputer.Speaker.begin();
    applySettings();
}
