// Metronome. Les clics sont joues par une tache a part : le dessin de l'ecran
// ne les retarde pas.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <atomic>
#include <esp_timer.h>
#include <math.h>

#include "apps.h"
#include "config.h"
#include "player.h"

namespace {

using namespace Player;

constexpr int MIN_BPM = 30, MAX_BPM = 260;
constexpr int CLICK_RATE = 16000, CLICK_SAMPLES = 400;  // 25 ms

int16_t click[CLICK_SAMPLES];
std::atomic<int> bpm{100};
std::atomic<bool> running{true};
std::atomic<bool> stopRequested{false};
std::atomic<bool> taskDone{true};
std::atomic<uint32_t> beats{0};

void clickTask(void*) {
    int64_t last = 0;  // heure du dernier temps, en microsecondes
    while (!stopRequested) {
        const int64_t period = 60000000LL / bpm;
        const int64_t now = esp_timer_get_time();
        if (running && now - last >= period) {
            M5Cardputer.Speaker.playRaw(click, CLICK_SAMPLES, CLICK_RATE, false, 1, 1, true);
            // Cale sur le temps precedent pour ne pas deriver, sauf au depart
            last = now - last < 2 * period ? last + period : now;
            beats++;
        }
        delay(1);
    }
    taskDone = true;
    vTaskDelete(nullptr);
}

const char* tempoName(int value) {
    return value < 60    ? "Largo"
           : value < 76  ? "Adagio"
           : value < 108 ? "Andante"
           : value < 120 ? "Moderato"
           : value < 168 ? "Allegro"
                         : "Presto";
}

void paintTempo() {
    auto& lcd = CardputerWifi::gfx();
    const int o = CardputerWifi::dy();
    lcd.fillRect(0, o, 206, 19, BLACK);
    lcd.setTextColor(DARKGREY);
    lcd.drawString(tr("METRONOME"), 8, 2 + o);
    lcd.drawRightString(tempoName(bpm), 184, 2 + o);
    lcd.fillRect(0, 23 + o, 240, 52, BLACK);
    lcd.drawString("<", 40, 36 + o);
    lcd.drawRightString(">", 200, 36 + o);
    lcd.setTextColor(WHITE);
    lcd.setFont(&Fonts::bold24);
    lcd.drawCentreString(String((int)bpm), 120, 24 + o);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr(running ? N_("BPM") : N_("BPM - stopped")), 120, 63 + o);
}

void drawTempo() {
    // En deux zones : l'icone Wi-Fi est a droite de la premiere
    CardputerWifi::buffered(0, 0, 206, 19, paintTempo);
    CardputerWifi::buffered(0, 23, 240, 52, paintTempo);
}

void drawScreen() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    drawWifiIcon();
    lcd.drawFastHLine(0, 20, 240, DIM);
    drawTempo();
    drawVolume();
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Left / Right : Tempo",
        "Hold the key : faster",
        "Up / Down : Volume",
        "P / Space : Start / Stop",
        "Del : Return",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void changeTempo(int step) {
    bpm = constrain(bpm + step, MIN_BPM, MAX_BPM);
    drawTempo();
}

void loopUi() {
    bool help = false;
    int shownX = -1, shownSize = 0;
    uint32_t seen = beats, beatAt = 0, nextRepeat = 0, lastFrame = 0;
    bool toRight = false;
    while (true) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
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
            } else if (c == ',' || c == '/') {
                changeTempo(c == ',' ? -1 : 1);
                nextRepeat = millis() + 400;
            } else if (isPause(c)) {
                running = !running;
                drawTempo();
            } else if (c == ';' || c == '.') {
                handleCommonKey(c);
            }
        }
        if (closeHelp) {
            help = false;
            shownX = -1;
            drawScreen();
        }

        const uint32_t now = millis();
        // Touche maintenue : le tempo defile
        const bool down = M5Cardputer.Keyboard.isKeyPressed(',');
        const bool up = M5Cardputer.Keyboard.isKeyPressed('/');
        if (!help && (down || up) && nextRepeat && now >= nextRepeat) {
            changeTempo(down ? -1 : 1);
            nextRepeat = now + 60;
        }

        if (seen != beats) {
            seen = beats;
            beatAt = now;
            toRight = !toRight;
        }
        if (!help && now - lastFrame >= 20) {
            lastFrame = now;
            // La bille touche un bord a chaque clic
            float phase = running ? (now - beatAt) * bpm / 60000.0f : 0.0f;
            phase = constrain(phase, 0.0f, 1.0f);
            const int x = 20 + int((toRight ? 1 - phase : phase) * 200);
            const int size = running && now - beatAt < 90 ? 10 : 6;
            if (x != shownX || size != shownSize) {
                CardputerWifi::buffered(0, 84, 240, 26, [&]() {
                    auto& lcd = CardputerWifi::gfx();
                    const int o = CardputerWifi::dy();
                    lcd.startWrite();
                    if (shownX >= 0) lcd.fillCircle(shownX, 96 + o, shownSize, BLACK);
                    lcd.drawFastHLine(20, 108 + o, 201, DIM);
                    lcd.fillCircle(x, 96 + o, size, color());
                    lcd.endWrite();
                });
                shownX = x;
                shownSize = size;
            }
        }
        delay(5);
    }
}

}  // namespace

void runMetronome() {
    CardputerWifi::beginSD();
    bpm = constrain(Config::getInt("tempo", 100), MIN_BPM, MAX_BPM);
    setupAudio();
    applySettings();
    for (int i = 0; i < CLICK_SAMPLES; i++) {
        const float fade = expf(-i / 80.0f);
        click[i] = int16_t(30000 * fade * sinf(2 * PI * 1600 * i / CLICK_RATE));
    }

    drawScreen();
    running = true;
    stopRequested = false;
    taskDone = false;
    if (xTaskCreatePinnedToCore(clickTask, "click", 4096, nullptr, 3, nullptr,
                                PRO_CPU_NUM) != pdPASS) {
        taskDone = true;
        CardputerWifi::showAndWait("Metronome", "Not enough memory");
        return;
    }
    loopUi();
    stopRequested = true;
    while (!taskDone) delay(10);
    Config::set("tempo", int(bpm));
}
