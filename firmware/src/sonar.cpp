#include "sonar.h"

#include <M5Cardputer.h>
#include <math.h>

namespace Sonar {
namespace {

constexpr int RATE = 16000, BLOCK = 1024, CHANNEL = 0;
constexpr float PING = 0.9f, TOTAL = 2.3f;  // duree d'un ping, puis de l'ensemble
// Le ping puis ses retours : retard, force et part d'aigus (chaque retour est plus sourd)
constexpr float DELAY[] = {0, .28f, .56f, .84f, 1.12f, 1.40f};
constexpr float GAIN[] = {1, .45f, .23f, .12f, .06f, .03f};
constexpr float BRIGHT[] = {1, .35f, .12f, .04f, 0, 0};
constexpr int ECHOES = 6;

// Un simple bip faible, sans echo : pour un appel repete pendant qu'un scan Bluetooth occupe deja
// le coeur 0 (voir beep(), plus bas), choisi avec l'utilisateur parmi plusieurs essais
constexpr float BEEP_FREQ = 1100.0f, BEEP_MS = 60.0f, BEEP_GAIN = 0.3f, BEEP_DECAY = 24.0f;
constexpr int BEEP_SAMPLES = int(RATE * BEEP_MS / 1000);

volatile bool running = false, wanted = false;

// Oscillateur et decroissance d'un echo, avances par rotation/multiplication au lieu de rappeler
// sinf()/expf() a chaque echantillon : le calcul est le meme (voir plus bas) mais bien moins couteux,
// pour ne jamais rater le temps reel pendant que le coeur partage son temps avec d'autres taches.
struct Echo {
    bool active = false;
    int elapsed = 0;
    float lowCos = 1, lowSin = 0, hiCos = 1, hiSin = 0;  // phase de la cloche 880 Hz et de son aigu 2429 Hz
    float decayLow = 1, decayHigh = 1;                   // exp(-4x) et exp(-6x), mis a jour par multiplication
};

void task(void*) {
    static int16_t blocks[3][BLOCK];
    int slot = 0;

    // Increments de phase (rotation complexe) et facteurs de decroissance par echantillon, prepares une
    // fois pour toute la lecture : un ping est toujours la meme cloche a 880 Hz, meme partiel aigu a
    // 2429 Hz et memes decroissances exp(-4x)/exp(-6x) que l'ancien calcul direct, juste avance pas a pas.
    const float lowAngle = 2 * PI * 880.0f / RATE, hiAngle = 2 * PI * 2429.0f / RATE;
    const float lowCosD = cosf(lowAngle), lowSinD = sinf(lowAngle);
    const float hiCosD = cosf(hiAngle), hiSinD = sinf(hiAngle);
    const float decay4 = expf(-4.0f / RATE), decay6 = expf(-6.0f / RATE);
    const int pingSamples = int(PING * RATE), edgeSamples = int(0.005f * RATE);
    int startSample[ECHOES];
    for (int k = 0; k < ECHOES; k++) startSample[k] = int(DELAY[k] * RATE);

    static Echo echoes[ECHOES];
    for (Echo& e : echoes) e = Echo();

    for (int done = 0; wanted && done < int(TOTAL * RATE); done += BLOCK) {
        int16_t* out = blocks[slot];
        for (int i = 0; i < BLOCK; i++) {
            const int n = done + i;
            float sum = 0;
            for (int k = 0; k < ECHOES; k++) {
                Echo& e = echoes[k];
                if (!e.active && n == startSample[k]) {
                    e = Echo();
                    e.active = true;
                }
                if (!e.active) continue;
                const float edge = e.elapsed < edgeSamples ? float(e.elapsed) / edgeSamples : 1;  // pas de claquement au depart
                const float high = BRIGHT[k] > 0 ? 0.5f * BRIGHT[k] * e.hiSin * e.decayHigh : 0;
                sum += GAIN[k] * (e.lowSin + high) * e.decayLow * edge;
                const float lc = e.lowCos * lowCosD - e.lowSin * lowSinD, ls = e.lowSin * lowCosD + e.lowCos * lowSinD;
                e.lowCos = lc;
                e.lowSin = ls;
                const float hc = e.hiCos * hiCosD - e.hiSin * hiSinD, hs = e.hiSin * hiCosD + e.hiCos * hiSinD;
                e.hiCos = hc;
                e.hiSin = hs;
                e.decayLow *= decay4;
                e.decayHigh *= decay6;
                if (++e.elapsed >= pingSamples) e.active = false;
            }
            out[i] = int16_t(constrain(sum * 17000, -32000.0f, 32000.0f));
        }
        // attend tout seul qu'une place se libere dans la file du haut-parleur
        M5Cardputer.Speaker.playRaw(out, BLOCK, RATE, false, 1, CHANNEL, false);
        slot = (slot + 1) % 3;
    }
    while (wanted && M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(10);
    if (!wanted) M5Cardputer.Speaker.stop(CHANNEL);
    running = false;
    vTaskDelete(nullptr);
}

// Un seul bloc, sans echo : largement sous la taille d'un bloc du ping (960 echantillons pour 60 ms),
// calcule et joue d'un coup, assez court et leger pour ne jamais manquer son tour face a d'autres taches.
void beepTask(void*) {
    static int16_t out[BEEP_SAMPLES];
    for (int i = 0; i < BEEP_SAMPLES; i++) {
        const float t = float(i) / RATE;
        const float edge = t < 0.003f ? t / 0.003f : 1;  // pas de claquement au depart
        const float v = sinf(2 * PI * BEEP_FREQ * t) * expf(-BEEP_DECAY * t) * edge * BEEP_GAIN;
        out[i] = int16_t(constrain(v * 32000.0f, -32000.0f, 32000.0f));
    }
    M5Cardputer.Speaker.playRaw(out, BEEP_SAMPLES, RATE, false, 1, CHANNEL, false);
    while (wanted && M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(5);
    if (!wanted) M5Cardputer.Speaker.stop(CHANNEL);
    running = false;
    vTaskDelete(nullptr);
}

}  // namespace

void play() {
    if (running) return;
    running = wanted = true;
    if (xTaskCreatePinnedToCore(task, "sonar", 4096, nullptr, 2, nullptr, PRO_CPU_NUM) != pdPASS) running = false;
}

void beep() {
    if (running) return;
    running = wanted = true;
    // Sur le coeur de l'ecran (APP_CPU_NUM), a la meme priorite que loop() : les deux se partagent le
    // temps processeur au lieu que l'un fige l'autre. L'appelant type (Find Tracker) occupe deja le
    // coeur 0 avec un scan Bluetooth ; c'est pour ca que ce bip-la ne s'y calcule pas.
    if (xTaskCreatePinnedToCore(beepTask, "beep", 2048, nullptr, 1, nullptr, APP_CPU_NUM) != pdPASS) running = false;
}

void stop() {
    wanted = false;
    while (running) delay(5);
}

bool playing() { return running; }

}  // namespace Sonar
