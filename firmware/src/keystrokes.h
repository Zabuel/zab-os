// Les codes de touches qu'un clavier envoie pour obtenir un caractere, selon la disposition reglee sur le PC.
// Communs au clavier (Keyboard) et au coffre.
#pragma once
#include <stdint.h>

namespace Keys {

// Modificateurs d'un rapport clavier
constexpr uint8_t CTRL = 0x01, SHIFT_MOD = 0x02, ALT = 0x04, WIN = 0x08, ALTGR = 0x40;

struct Stroke {
    uint8_t usage;  // code de la touche, 0 : rien
    uint8_t mods;
    bool dead;  // accent en attente : une espace le fait sortir seul
};

Stroke usStroke(char c);  // PC en QWERTY americain
Stroke frStroke(char c);  // PC en AZERTY francais

}  // namespace Keys
