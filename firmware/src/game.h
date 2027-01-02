// Ce que partagent les jeux : image en palette, ecrans de debut et de fin, inclinaison et sons.
#pragma once

#include <Arduino.h>
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>

namespace Game {

enum Ink : uint8_t { BACK, THEME, LIGHT, GREY, BAD, GOOD, SKY, SUN, SKIN, WOOD, JEANS };

// Image de tout l'ecran en 16 couleurs (16 Ko) : pas de scintillement, peu de memoire
struct Canvas : M5Canvas {
    Canvas();
    bool ok = false;
    void show() { pushSprite(0, 0); }
};

bool leaving(const CardputerWifi::Keys& keys);  // Del ou Esc
// H pendant le jeu : revoir les regles de intro(), une touche pour reprendre (vrai)
bool help(const CardputerWifi::Keys& keys);
// Regles puis Entree (vrai) ; Del ou Esc (faux). "extra" : touche en plus, renvoyee dans "pressed"
bool intro(const char* title, const char* const* lines, int count, const char* extra = nullptr,
           char* pressed = nullptr);
bool again(const String& title, const String& line, const String& second = "");  // Entree : rejouer
int best(const char* key, int score);  // meilleur score, mis a jour sur la carte

// Ou roulerait une bille, en degres (x vers la droite, y vers le bas de l'ecran)
bool slope(float& x, float& y);

void beep(int frequency, int ms);
// Le bruit et l'eclair d'une explosion
void bang(Canvas& g);
// Trait epais en couleur de palette
void thick(Canvas& g, int x0, int y0, int x1, int y1, int radius, uint8_t ink);
// Message quand la memoire manque
void noMemory(const char* title);
// Attend en lisant le clavier ; faux si on demande a partir
bool wait(uint32_t ms);

}  // namespace Game
