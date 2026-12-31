// Ce qui continue quand on quitte son appli : chronometre, compte a rebours, Pomodoro et reveil.
// Surveille a chaque lecture du clavier, donc dans toutes les applis : l'alerte s'affiche par-dessus.
#pragma once

#include <Arduino.h>
#include <time.h>
#include <vector>

namespace Background {

// Temps ecoule, a travers les pauses
struct Clock {
    bool running = false;
    uint32_t since = 0, stored = 0;  // ms

    uint32_t elapsed() const { return stored + (running ? millis() - since : 0); }
    bool started() const { return running || stored; }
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

struct Down {
    Clock clock;
    uint32_t length = 0;  // s
    uint32_t rang = 0;    // nombre de sonneries : l'appli voit ainsi que le temps est ecoule
    uint32_t left() const { return length - min(length, clock.elapsed() / 1000); }
};

extern Clock stopwatch;
extern std::vector<uint32_t> laps;
extern Down countdown, pomodoro;
extern time_t alarmAt;    // prochaine sonnerie du reveil (0 : pas arme)
extern bool alarmShown;   // l'appli Alarm est ouverte : elle sonne elle-meme

void begin();             // au demarrage : branche la surveillance, reprend apres un redemarrage
void keep();              // juste avant un redemarrage
uint32_t nextDue();       // secondes avant la prochaine fin de compte a rebours (UINT32_MAX : aucune)
uint8_t dots();             // ce qui est en route, un bit par couleur
void drawDots(int x, int y);  // un point de couleur par chose en route

}  // namespace Background
