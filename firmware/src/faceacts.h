// Petits numeros du visage, joues a la demande. Comme face.h, sans Arduino : les
// apercus sur le PC utilisent le meme code.
#pragma once

#include <string.h>

#include "face.h"

namespace face {

struct Act {
    const char* name;  // le nom envoye par le serveur
    uint32_t ms;       // duree
};
constexpr Act ACTS[] = {{"joie", 2200},  {"surprise", 2000}, {"triste", 2500}, {"pensif", 2500}, {"fache", 2200},
                        {"dodo", 3200},  {"clin", 1800},     {"danse", 3600},  {"rire", 2600},   {"regarde", 3600},
                        {"grimace", 2600}, {"tournis", 3000}, {"baille", 2800}, {"suspense", 2000},
                        {"pet", 1400},    {"rot", 1200},    {"respire", 10000}};
constexpr int ACT_COUNT = sizeof(ACTS) / sizeof(ACTS[0]);

inline int actIndex(const char* name) {
    for (int i = 0; i < ACT_COUNT; i++) {
        if (!strcmp(ACTS[i].name, name)) return i;
    }
    return -1;
}

// La pose du numero "act" a l'instant t (ms depuis son debut)
inline Pose actPose(int act, uint32_t t) {
    Pose p;
    const float s = t / 1000.0f;
    const char* name = ACTS[act].name;
    if (!strcmp(name, "joie")) {
        p.emotion = JOY;
        p.lookY = -fabsf(sinf(s * 6)) * 0.6f;  // petits bonds
    } else if (!strcmp(name, "surprise")) {
        p.emotion = t < 300 ? NEUTRAL : SURPRISE;
    } else if (!strcmp(name, "triste")) {
        p.emotion = SAD;
        p.lookY = 0.8f;
    } else if (!strcmp(name, "pensif")) {
        p.state = WAITING;
        p.emotion = THINKING;
        p.lookX = sinf(s * 2.4f) * 0.8f;
        p.lookY = -0.8f;
    } else if (!strcmp(name, "fache")) {
        p.emotion = FOCUS;
        p.lookX = t > 500 && t < 1500 ? sinf(s * 28) * 0.35f : 0;  // il tremble
    } else if (!strcmp(name, "dodo")) {
        p.emotion = SLEEPY;
        p.blink = t < 900 ? 0 : t < 2700 ? 1 : 0;
        p.lookY = t < 2700 ? 0.7f : 0;
    } else if (!strcmp(name, "clin")) {
        p.emotion = t > 300 ? JOY : NEUTRAL;
        p.wink = (t > 500 && t < 850) || (t > 1050 && t < 1400) ? 1 : 0;
    } else if (!strcmp(name, "danse")) {
        p.emotion = JOY;
        p.lookX = sinf(s * 7);
        p.lookY = -fabsf(cosf(s * 7)) * 0.8f;
        p.wink = (t / 900) % 4 == 2 ? 1 : 0;
    } else if (!strcmp(name, "rire")) {
        p.state = SPEAKING;
        p.emotion = JOY;
        p.level = 0.35f + 0.65f * fabsf(sinf(s * 11));
        p.lookY = sinf(s * 22) * 0.35f;
    } else if (!strcmp(name, "grimace")) {
        p.state = SPEAKING;
        p.emotion = JOY;
        p.wink = (t / 350) % 2 ? 1 : 0;
        p.level = (t / 350) % 2 ? 1.0f : 0.1f;
        p.lookX = sinf(s * 9) * 0.7f;
    } else if (!strcmp(name, "tournis")) {  // les yeux tournent, de moins en moins vite
        const float turn = s * (11 - 2.5f * s);
        p.emotion = t < 2400 ? SURPRISE : SLEEPY;
        p.lookX = cosf(turn);
        p.lookY = sinf(turn);
    } else if (!strcmp(name, "baille")) {
        const bool wide = t > 500 && t < 2000;
        p.state = wide ? SPEAKING : IDLE;
        p.emotion = SLEEPY;
        p.level = wide ? sinf((t - 500) / 1500.0f * 3.14159f) : 0;
        p.blink = t > 900 && t < 1800 ? 1 : 0;
    } else if (!strcmp(name, "suspense")) {
        p.emotion = FOCUS;
        p.lookX = sinf(s * (4 + s * 5));
    } else if (!strcmp(name, "pet")) {  // yeux fermes, soulage
        p.blink = 1;
        p.lookY = 0.3f;
    } else if (!strcmp(name, "rot")) {  // grands yeux, bouche ouverte
        p.state = SPEAKING;
        p.emotion = SURPRISE;
        p.level = t < 800 ? 1.0f : 0.3f;
    } else if (!strcmp(name, "respire")) {
        // 4 s d'introduction, puis 6 fois 5 s d'inspiration et 5 s d'expiration :
        // le meme rythme que le son prepare par le PC (skills/respiration.py)
        if (t >= 64000) {
            p.emotion = JOY;
        } else if (t >= 4000) {
            const float phase = ((t - 4000) % 10000) / 10000.0f;
            const float air = 0.5f - 0.5f * cosf(phase * 6.28318f);  // poumons pleins : 1
            p.state = LISTENING;  // les yeux grandissent avec "level"
            p.level = air;
            p.blink = 0.75f * (1 - air);
            p.lookY = 0.4f - 0.8f * air;
        }
    } else {  // regarde autour de lui
        static const float X[] = {-1, 1, 0, 0, 0}, Y[] = {0, 0, -1, 1, 0};
        const int step = (t / 700) % 5;
        p.lookX = X[step];
        p.lookY = Y[step];
    }
    return p;
}

}  // namespace face
