// La radio du Cap LoRa (SX1262), en ecoute seule : on mesure la force du signal frequence par
// frequence, sans rien emettre. Elle partage le bus SPI de la carte SD.
#pragma once

#include <Arduino.h>

namespace Lora {

bool begin();  // faux : pas de module
// Une mesure a la frequence donnee ; le niveau vaut -dBm (52 : -52 dBm)
uint8_t measure(float mhz);
void end();    // radio endormie, antenne coupee

}  // namespace Lora
