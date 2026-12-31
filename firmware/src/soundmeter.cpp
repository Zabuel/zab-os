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
#include "pixelfont.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr uint32_t RATE = 16000;
constexpr int BLOCK = 256;    // echantillons : 16 ms
constexpr int BLOCKS = 4;     // deux chez le micro, les autres pendant qu'on lit
constexpr int MEASURE = 512;  // le niveau se mesure sur deux blocs
constexpr float FULL_SCALE_DB = 108;  // niveau sature, preampli a 0 dB

// Niveau efficace du bloc, sans sa composante continue
float decibels(const int16_t* samples, int offset) {
    int64_t sum = 0;
    for (int i = 0; i < MEASURE; i++) sum += samples[i];
    const float mean = float(sum) / MEASURE;
    float power = 0;
    for (int i = 0; i < MEASURE; i++) {
        const float value = samples[i] - mean;
        power += value * value;
    }
    const float rms = max(sqrtf(power / MEASURE), 1.0f);
    return 20 * log10f(rms / 32768) + FULL_SCALE_DB - micGainDb() + offset;
}

void drawLevel(float now, float low, float high, int offset) {
    CardputerWifi::buffered(0, 22, 240, 39, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 22 + y, 240, 39, BLACK);
        char figure[8];
        snprintf(figure, sizeof(figure), "%3d", constrain(int(lroundf(now)), 0, 999));
        drawSmallDigits(lcd, 4, 23 + y, figure, 4, now >= 85 ? RED : now >= 70 ? AMBER : WHITE);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(DARKGREY);
        lcd.drawString("dB", 90, 42 + y);
        if (offset) lcd.drawString(String(tr("Cal")) + " : " + (offset > 0 ? "+" : "") + String(offset), 90, 24 + y);
        // Min et Max en gros pixels, cales a droite
        for (int i = 0; i < 2; i++) {
            char value[8];
            snprintf(value, sizeof(value), "%3d", constrain(int(lroundf(i ? high : low)), 0, 999));
            const int top = 25 + i * 18 + y;
            Pixels::text(lcd, i ? "MAX" : "MIN", 178, top + 7, 1, color());
            Pixels::text(lcd, value, 200, top, 2, color());
        }
    });
}

// La sensibilite du micro est en haut : tout le bas revient au visualiseur
void drawScreen() {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader("SOUND METER", "+" + String(micGainDb()) + " dB");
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
    uint32_t drawn = 0, figured = 0;
    int settle = 20;  // le codec met un moment a s'eveiller
    uint32_t queued = 0, read = 0;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == CardputerWifi::HELP_KEY) {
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
                settle = 6;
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

        // Le micro a toujours un bloc d'avance : aucun trou
        while (M5Cardputer.Mic.isRecording() < 2) {
            M5Cardputer.Mic.record(samples + (queued % BLOCKS) * BLOCK, BLOCK, RATE);
            queued++;
        }
        while (read + M5Cardputer.Mic.isRecording() < queued) {
            const int16_t* block = samples + (read % BLOCKS) * BLOCK;
            read++;
            if (settle > 0) {
                settle--;
                continue;
            }
            feedScope(block, BLOCK, RATE);
            if (read % 2) continue;  // deux blocs qui se suivent font une mesure
            const float level = decibels(samples + ((read - 2) % BLOCKS) * BLOCK, offset);
            // Monte vite, redescend doucement : le chiffre reste lisible
            shown += (level - shown) * (level > shown ? 0.7f : 0.35f);
            low = min(low, level);
            high = max(high, level);
        }
        if (!help) {
            if (redraw) {
                redraw = false;
                drawScreen();
                drawn = 0;
            }
            if (millis() - drawn >= 16 && high > 0) {
                drawn = millis();
                updateVisualizer();
                if (millis() - figured > 100) {
                    figured = millis();
                    drawLevel(shown, low, high, offset);
                }
            }
        }
        delay(1);
    }
}

}  // namespace

void runSoundMeter() {
    openApp();
    std::unique_ptr<int16_t[]> samples(new (std::nothrow) int16_t[BLOCKS * BLOCK]);
    if (!samples) {
        CardputerWifi::showAndWait("Sound Meter", "Not enough memory");
        return;
    }
    M5Cardputer.Speaker.end();
    if (M5Cardputer.Mic.begin()) {
        applyMicGain();
        setVisualizerBottom(135);
        loopUi(samples.get());
        setVisualizerBottom(110);
        while (M5Cardputer.Mic.isRecording()) delay(1);  // il ecrit encore
        M5Cardputer.Mic.end();
    } else {
        CardputerWifi::showAndWait("Sound Meter", "Microphone unavailable");
    }
    M5Cardputer.Speaker.begin();
    applySettings();
}
