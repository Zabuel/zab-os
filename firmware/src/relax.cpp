// Relax : des sons calmes calcules en direct, sans fichier. Comme pour le
// lecteur, le son est produit dans sa propre tache.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <atomic>
#include <math.h>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;

constexpr uint32_t RATE = 22050;
constexpr int TIMERS[] = {0, 15, 30, 60, 90};  // minutes, 0 : sans fin
constexpr int TIMER_COUNT = sizeof(TIMERS) / sizeof(TIMERS[0]);
constexpr float FADE_MS = 30000;  // le son baisse avant l'arret

const char* const SOUNDS[] = {"White Noise", "Pink Noise", "Brown Noise", "Rain", "Thunderstorm",
                              "Ocean Waves", "Wind",       "Campfire",    "Fan"};
constexpr int SOUND_COUNT = sizeof(SOUNDS) / sizeof(SOUNDS[0]);
enum { WHITE_NOISE, PINK_NOISE, BROWN_NOISE, RAIN, STORM, OCEAN, WIND, FIRE, FAN };

std::atomic<int> sound{0};
std::atomic<bool> paused{false};
std::atomic<bool> stopRequested{false};
std::atomic<bool> taskDone{true};
std::atomic<float> fade{1.0f};

// ---------------------------------------------------------------- synthese

struct Generator {
    uint32_t seed = esp_random() | 1;
    float b0 = 0, b1 = 0, b2 = 0, brown = 0, low = 0, band = 0, soft = 0;
    float drop = 0, crack = 0, thunder = 0, strike = 0, rumble = 0;
    float phase = 0, period = 9, tone = 0.1f, target = 0.1f, hum = 0;
    float soft2 = 0;
    uint32_t wait = 0, next = RATE * 3;

    float unit() {  // 0 a 1
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (seed >> 8) * (1.0f / 16777216.0f);
    }
    float white() { return unit() * 2 - 1; }

    float pink(float w) {
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        return (b0 + b1 + b2 + w * 0.1848f) * 0.22f;
    }

    float brownian(float w) {
        brown = (brown + 0.02f * w) / 1.02f;
        return brown * 3.5f;
    }

    // Filtre passe-bande : "f" sa frequence, "q" sa largeur
    float bandpass(float input, float f, float q) {
        low += f * band;
        band += f * (input - low - q * band);
        return band;
    }

    // "tone" glisse vers une valeur tiree au hasard toutes les "every" mesures
    void wander(uint32_t every, float from, float to, float speed) {
        if (!wait--) {
            wait = every;
            target = from + unit() * (to - from);
        }
        tone += (target - tone) * speed;
    }

    float rain(float w) {
        // Un fond chuintant et des gouttes qui claquent
        soft += 0.5f * (w - soft);
        if (unit() < 0.004f) drop = 0.25f + unit() * 0.75f;
        drop *= 0.985f;
        return (w - soft) * 0.22f + pink(w) * 0.25f + drop * white() * 0.45f;
    }

    // Chauffage de voiture : un souffle d'air feutre et le ronron du moteur
    float heater() {
        soft += 0.16f * (white() - soft);
        soft2 += 0.16f * (soft - soft2);  // deux filtres : sans sifflement
        wander(RATE * 3, 0.9f, 1.1f, 0.00005f);
        hum += TWO_PI * 95 / RATE;
        if (hum > TWO_PI) hum -= TWO_PI;
        return (soft2 * 1.3f + brownian(white()) * 0.3f) * tone + (sinf(hum) + 0.4f * sinf(2 * hum)) * 0.025f;
    }

    float render(int kind) {
        const float w = white();
        switch (kind) {
            case WHITE_NOISE: return w * 0.35f;
            case PINK_NOISE: return pink(w) * 0.8f;
            case BROWN_NOISE: return brownian(w) * 0.9f;
            case RAIN: return rain(w);
            case STORM: {
                if (!next--) {  // un eclair toutes les 8 a 25 secondes
                    next = RATE * (8 + unit() * 17);
                    strike = 0.6f + unit() * 0.6f;
                }
                strike *= 0.99996f;                        // long roulement
                thunder += (strike - thunder) * 0.0006f;  // montee
                wander(RATE / 12, 0.2f, 1.0f, 0.001f);
                rumble += 0.04f * (brownian(white()) - rumble);
                return rain(w) * 0.8f + rumble * thunder * tone * 6.0f;
            }
            case OCEAN: {
                phase += 1.0f / (period * RATE);
                if (phase >= 1) {
                    phase -= 1;
                    period = 7 + unit() * 6;
                }
                float swell = 0.5f - 0.5f * cosf(TWO_PI * phase);
                swell *= swell;
                return brownian(w) * (0.25f + 0.55f * swell) + pink(white()) * swell * 0.7f;
            }
            case WIND:
                wander(RATE * 2, 0.04f, 0.22f, 0.00008f);
                return bandpass(w, tone, 0.35f) * (0.18f + tone * 1.5f);
            case FIRE: {
                if (unit() < 0.0005f) crack = unit() < 0.06f ? 1.0f : 0.15f + unit() * 0.4f;
                crack *= 0.975f;
                return brownian(w) * 0.45f + crack * white() * 0.8f;
            }
            default: return heater();  // Fan
        }
    }
};

void audioTask(void*) {
    Generator generator;
    int playing = sound;
    float gain = 0;  // monte en douceur, aussi a chaque changement de son
    out.SetRate(RATE);
    while (!stopRequested) {
        if (paused) {
            out.expectGap();
            gain = 0;
            delay(10);
            continue;
        }
        if (playing != sound) {
            playing = sound;
            generator = Generator();
            gain = 0;
        }
        for (int i = 0; i < 256; i++) {
            gain = min(1.0f, gain + 1.0f / (RATE / 2));
            const float value = generator.render(playing) * gain * fade;
            const int16_t v = constrain(int(value * 26000), -32000, 32000);
            int16_t sample[2] = {v, v};
            while (!out.ConsumeSample(sample)) {
            }
        }
        delay(1);  // le chien de garde de ce coeur doit pouvoir passer
    }
    out.stop();
    taskDone = true;
    vTaskDelete(nullptr);
}

// ---------------------------------------------------------------- interface

int timer = 0;           // indice dans TIMERS
int duration = 0;        // minutes d'ecoute, 0 : sans fin
bool asked = false;      // lancee a la voix : l'ecran s'eteint a la fin
uint32_t remaining = 0;  // ms d'ecoute restantes

void drawHeader() { Widgets::drawHeader("RELAX", String(sound + 1) + " / " + String(SOUND_COUNT)); }

// Temps restant avant l'arret, a la place du trait sous l'en-tete
void drawProgress() {
    auto& lcd = M5Cardputer.Display;
    const int width = duration ? int(uint64_t(remaining) * 240 / (duration * 60000UL)) : 0;
    lcd.fillRect(0, 20, width, 2, CYAN_UI);
    lcd.fillRect(width, 20, 240 - width, 2, DIM);
}

void drawTimer() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(128, 116, 54, 19, BLACK);
    lcd.setTextColor(duration ? color() : DARKGREY);
    lcd.drawString(duration ? String((remaining + 59999) / 60000) + " min" : String("No end"), 132, 119);
}

void drawScreen() {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader();
    drawProgress();
    drawTitle(SOUNDS[sound]);
    drawVolume();
    drawTimer();
    clearMiddle();
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Left / Right : Other sound",
        "P / Space : Play / Pause",
        "Up / Down : Volume",
        "T : Sleep timer",
        "C : Visualizer color",
        "V : Visualizer style",
        "Del : Back",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void restartTimer() {
    remaining = duration * 60000UL;
    fade = 1.0f;
}

void loopUi() {
    uint32_t lastFrame = 0, lastTick = millis(), overlayUntil = 0, shownMinutes = 0;
    bool help = false, redraw = true, done = false;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del && !help) return;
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
                break;
            }
            if (help) {
                scrollHelp(c);
                continue;
            }
            if (c == ',' || c == '/') {
                sound = (sound + (c == '/' ? 1 : SOUND_COUNT - 1)) % SOUND_COUNT;
                Config::set("relaxSound", sound);
                drawHeader();
                drawTitle(SOUNDS[sound]);
                redraw = true;
            } else if (isPause(c)) {
                if (done) restartTimer();
                done = false;
                paused = !paused;
                drawTimer();
                redraw = true;
            } else if (c == 't' || c == 'T') {
                timer = (timer + 1) % TIMER_COUNT;
                duration = TIMERS[timer];
                Config::set("relaxTimer", timer);
                restartTimer();
                done = false;
                drawTimer();
                drawProgress();
            } else if (const uint32_t overlay = handleCommonKey(c)) {
                if (overlay > 1) overlayUntil = millis() + overlay;
                redraw = true;
            }
        }
        if (closeHelp) {
            help = false;
            redraw = true;
            overlayUntil = 0;
            drawScreen();
        }

        // Minuterie : seul le temps d'ecoute compte
        const uint32_t now = millis();
        if (!paused && duration) {
            remaining -= min(remaining, now - lastTick);
            fade = min(1.0f, remaining / FADE_MS);
            if (!remaining) {
                paused = true;
                done = true;
                redraw = true;
                if (asked) CardputerWifi::sleepScreen();
            }
        }
        lastTick = now;

        if (!help) {
            if (overlayUntil && now >= overlayUntil) {
                overlayUntil = 0;
                redraw = true;
            }
            if (!overlayUntil && now - lastFrame >= 40) {
                lastFrame = now;
                if (redraw) {
                    redraw = false;
                    clearMiddle();
                    if (paused) drawMessage(done ? "Timer done" : "Paused", AMBER);
                }
                if (!paused) updateVisualizer();
            }
            const uint32_t minutes = (remaining + 59999) / 60000;
            if (minutes != shownMinutes) {
                shownMinutes = minutes;
                drawTimer();
                drawProgress();
            }
        }
        delay(5);
    }
}

}  // namespace

void runRelax() {
    Widgets::openApp();
    sound = abs(Config::getInt("relaxSound", 0)) % SOUND_COUNT;
    timer = abs(Config::getInt("relaxTimer", 0)) % TIMER_COUNT;
    duration = TIMERS[timer];
    int wantedSound, minutes;  // demande a la voix, sans changer les reglages
    asked = sscanf(appArgs.c_str(), "%d;%d", &wantedSound, &minutes) == 2;
    appArgs = "";
    if (asked) {
        sound = constrain(wantedSound, 0, SOUND_COUNT - 1);
        duration = constrain(minutes, 0, 240);
    }
    restartTimer();
    paused = false;
    stopRequested = false;
    taskDone = false;
    drawScreen();
    if (xTaskCreatePinnedToCore(audioTask, "relax", 8192, nullptr, 2, nullptr, PRO_CPU_NUM) != pdPASS) {
        taskDone = true;
        CardputerWifi::showAndWait("Relax", "Not enough memory");
        return;
    }
    loopUi();
    CardputerWifi::wakeScreen();
    stopRequested = true;
    while (!taskDone) delay(10);
}
