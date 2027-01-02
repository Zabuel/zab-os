// Capture d'ecran par le bouton G0 (BtnGO), dans toutes les applis : /zab/screenshot/shot-0001.bmp
#pragma once

namespace Screenshot {

void begin();             // apres M5Cardputer.begin()
void poll();              // depuis la boucle principale : enregistre l'ecran si G0 a ete presse
void enable(bool allow);  // faux quand la carte est pretee au PC
bool enabled();
void forget();            // l'appui en cours sert a autre chose (reveil)

}  // namespace Screenshot
