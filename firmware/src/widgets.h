// Elements d'ecran communs : en-tete, bas d'ecran et grands chiffres en pixels.
#pragma once

#include <M5Cardputer.h>

namespace Widgets {

constexpr int DIGITS_H = 45;  // hauteur des grands chiffres

String hms(uint32_t seconds);  // "HH:MM:SS"

// Les memes chiffres en plus petit, dans une image en cours : "cell" est le pas de la grille et le
// texte ne contient que des chiffres et des espaces (une case toute eteinte)
void drawSmallDigits(lgfx::LovyanGFX& g, int x, int y, const String& digits, int cell, uint16_t ink);

// Chiffres, ":" et ".", sur une zone de "area" lignes a partir de "top".
// "cursor" souligne un chiffre (-1 : aucun) ; "lit" faux eteint tout
void drawTime(int top, int area, const String& time, int cursor = -1, bool lit = true);

void drawHeader(const char* title, const String& right);  // avec l'icone Wi-Fi
void drawFooter(const String& left);                      // une information, jamais les touches

void openApp();  // carte, couleur, son, ecran vide

}  // namespace Widgets
