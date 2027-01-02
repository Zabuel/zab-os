// Petits outils de pixel art des jeux : lettres en gros pixels, reliefs et sprites.
// Tout se dessine dans un bufferedScreen : memes appels, meme image a chaque bande.
#pragma once

#include <Arduino.h>
#include <CardputerWifiUI.h>

namespace Pix {

constexpr uint16_t rgb(int r, int g, int b) { return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3); }

constexpr uint16_t INK = rgb(15, 12, 25), WHITE_ = 0xFFFF, PAPER = rgb(250, 245, 225), YELLOW_ = rgb(255, 215, 40),
                   RED_ = rgb(235, 50, 50), GREEN_ = rgb(60, 200, 70), BLUE_ = rgb(60, 130, 255);

// Couleur d'une lettre de sprite
struct Dye {
    char letter;
    uint16_t color;
};

int width(const char* text, int k);  // en points, "k" : cote d'un point
// Lettres majuscules, chiffres et signes ; "shadow" : ombre portee (-1 : aucune)
void text(lgfx::LovyanGFX& g, const char* text, int x, int y, int k, uint16_t ink, int32_t shadow = -1);
void mid(lgfx::LovyanGFX& g, const char* text, int cx, int y, int k, uint16_t ink, int32_t shadow = -1);
// Un texte traduit, centre : en pixels, ou avec la police de l'appareil (japonais)
void label(lgfx::LovyanGFX& g, const char* english, int cx, int y, int k, uint16_t ink, int32_t shadow = INK);
// Case en relief : clair en haut a gauche, sombre en bas a droite
void bevel(lgfx::LovyanGFX& g, int x, int y, int w, int h, uint16_t face, uint16_t light, uint16_t dark, int t = 2);
void sprite(lgfx::LovyanGFX& g, int x, int y, const char* const* rows, int count, const Dye* dyes, int dyeCount,
            int k = 1);

}  // namespace Pix
