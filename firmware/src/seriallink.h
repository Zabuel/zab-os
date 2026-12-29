// Acces a la carte SD depuis le PC par le cable USB (port serie), pour le
// script de deploiement. Actif seulement sur le menu principal.
#pragma once

namespace SerialLink {
void begin();
void poll();  // traite une commande s'il y en a une
}
