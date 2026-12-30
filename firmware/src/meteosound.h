// Pluie, orage et vent, communs a Relax et a Car Travel. Rien ne depend d'Arduino.
#pragma once

#include <math.h>
#include <stdint.h>

namespace meteo {

struct Noise {
    uint32_t seed;
    Noise(uint32_t start = 0x2545F491) : seed(start) {}
    float unit() {  // 0 a 1
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (seed >> 8) * (1.0f / 16777216.0f);
    }
    float white() { return unit() * 2 - 1; }
};

// "tone" glisse vers une valeur tiree au hasard toutes les "every" mesures
struct Drift {
    float tone = 0.1f, target = 0.1f;
    uint32_t wait = 0;
    float step(Noise& noise, uint32_t every, float from, float to, float speed) {
        if (!wait--) {
            wait = every;
            target = from + noise.unit() * (to - from);
        }
        tone += (target - tone) * speed;
        return tone;
    }
};

// Un fond chuintant et des gouttes qui claquent
struct Rain {
    float b0 = 0, b1 = 0, b2 = 0, soft = 0, drop = 0;
    float render(Noise& noise) {
        const float w = noise.white();
        soft += 0.5f * (w - soft);
        if (noise.unit() < 0.004f) drop = 0.25f + noise.unit() * 0.75f;
        drop *= 0.985f;
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        const float pink = (b0 + b1 + b2 + w * 0.1848f) * 0.22f;
        return (w - soft) * 0.22f + pink * 0.25f + drop * noise.white() * 0.45f;
    }
};

// Le tonnerre : un eclair toutes les 8 a 25 secondes, puis un long roulement
struct Thunder {
    Drift drift;
    float brown = 0, rumble = 0, level = 0, strike = 0;
    uint32_t next = 0;
    bool started = false;
    float render(Noise& noise, uint32_t rate) {
        if (!started) {
            started = true;
            next = rate * 3;
        }
        if (!next--) {
            next = rate * (8 + noise.unit() * 17);
            strike = 0.6f + noise.unit() * 0.6f;
        }
        strike *= 0.99996f;                   // long roulement
        level += (strike - level) * 0.0006f;  // montee
        const float tone = drift.step(noise, rate / 12, 0.2f, 1.0f, 0.001f);
        brown = (brown + 0.02f * noise.white()) / 1.02f;
        rumble += 0.04f * (brown * 3.5f - rumble);
        return rumble * level * tone * 6.0f;
    }
};

// Des rafales : un souffle dont la hauteur et la force varient
struct Wind {
    Drift drift;
    float low = 0, band = 0;
    float render(Noise& noise, uint32_t rate) {
        const float tone = drift.step(noise, rate * 2, 0.04f, 0.22f, 0.00008f);
        low += tone * band;
        band += tone * (noise.white() - low - 0.35f * band);
        return band * (0.18f + tone * 1.5f);
    }
};

}  // namespace meteo
