// Elements d'ecran communs : en-tete, bas d'ecran et grands chiffres en pixels.
#pragma once

#include <Arduino.h>

namespace Widgets {

constexpr int DIGITS_H = 45;  // hauteur des grands chiffres

String hms(uint32_t seconds);  // "HH:MM:SS"

// Chiffres, ":" et ".", sur une zone de "area" lignes a partir de "top".
// "cursor" souligne un chiffre (-1 : aucun) ; "lit" faux eteint tout
void drawTime(int top, int area, const String& time, int cursor = -1, bool lit = true);

void drawHeader(const char* title, const String& right);  // avec l'icone Wi-Fi
void drawFooter(const String& left);                      // une information, jamais les touches

void openApp();  // carte, couleur, son, ecran vide

}  // namespace Widgets
