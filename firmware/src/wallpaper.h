// Les fonds d'ecran du menu, dessines par le code : rien a charger, aucune memoire a reserver
#pragma once

#include <M5Cardputer.h>

namespace Wallpaper {

constexpr int COUNT = 11;  // le premier : aucun fond

const char* name(int index);  // en anglais, a traduire
int current();                // le fond choisi, retenu sur la carte SD
void select(int index);

// Peint les lignes top .. top + height - 1 de l'ecran ; "at" : la ligne de "g" ou tombe la ligne "top"
void paint(lgfx::LGFXBase& g, int top, int height, int at, int index = current());

}  // namespace Wallpaper
