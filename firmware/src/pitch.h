// Hauteur d'un son (algorithme YIN). Aucune dependance Arduino.
#pragma once

#include <math.h>
#include <stdint.h>

namespace Pitch {

constexpr float LOWEST = 55.0f, HIGHEST = 1000.0f;  // La1 a environ Si5
constexpr int MAX_LAG = 300;

// Frequence en Hz, ou 0 si le signal est trop faible ou sans periode nette.
// "level" recoit la force du signal (moyenne quadratique). "x" est filtre sur
// place.
inline float detect(int16_t* x, int count, float rate, float minLevel, float& level) {
    float mean = 0;
    for (int i = 0; i < count; i++) mean += x[i];
    mean /= count;
    // Passe-bas a 1200 Hz (deux poles) : le souffle du micro faussait les graves
    const float k = 1 - expf(-2 * 3.14159265f * 1200 / rate);
    float low = 0, lower = 0, energy = 0;
    for (int i = 0; i < count; i++) {
        low += k * (x[i] - mean - low);
        lower += k * (low - lower);
        x[i] = int16_t(lower);
        energy += lower * lower;
    }
    level = sqrtf(energy / count);

    const int minLag = int(rate / HIGHEST);
    int maxLag = int(rate / LOWEST) + 1;
    if (maxLag > MAX_LAG - 1) maxLag = MAX_LAG - 1;
    const int window = count - maxLag - 1;
    if (level < minLevel || window < maxLag) return 0;

    // Difference entre le signal et lui-meme decale, rapportee a sa moyenne
    static float score[MAX_LAG + 1];
    float sum = 0;
    score[0] = 1;
    for (int lag = 1; lag <= maxLag; lag++) {
        float difference = 0;
        for (int i = 0; i < window; i++) {
            const float d = float(x[i] - x[i + lag]);
            difference += d * d;
        }
        sum += difference;
        score[lag] = sum > 0 ? difference * lag / sum : 1;
    }

    // Premiere periode assez nette (evite de tomber une octave plus bas)
    int best = 0;
    for (int lag = minLag; lag < maxLag; lag++) {
        if (score[lag] < 0.15f) {
            while (lag + 1 < maxLag && score[lag + 1] < score[lag]) lag++;
            best = lag;
            break;
        }
    }
    if (!best) {
        best = minLag;
        for (int lag = minLag; lag < maxLag; lag++) {
            if (score[lag] < score[best]) best = lag;
        }
        if (score[best] > 0.3f) return 0;
    }

    // Affine entre deux echantillons par une parabole
    float period = best;
    const float a = score[best - 1], b = score[best], c = score[best + 1];
    const float curve = a - 2 * b + c;
    if (curve > 0) period += 0.5f * (a - c) / curve;
    return rate / period;
}

}  // namespace Pitch
