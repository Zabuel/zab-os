// Pilotage par le cable, pour les captures d'ecran (tools/capture_apps.py). N'existe que dans une version
// compilee avec ZAB_CAPTURE : le firmware ordinaire ne se laisse ni commander ni photographier ainsi.
//   ZAB RUN <appli>   ouvre une appli depuis le menu
//   ZAB KEY <touche>  enter, del, esc, tab, help, options, space ou un caractere
//   ZAB HOLD <touche> ctrl, space ou none : maintient (ou relache) une touche, pour les applis qui lisent
//                     M5Cardputer.Keyboard.keysState() au lieu des touches lues par CardputerWifi::readKeys()
//   ZAB VOLUME <n>    regle le volume (0 a 100), par exemple tres bas pour des captures silencieuses
//   ZAB WHERE         "WHERE <chemin>" : le menu ouvert et l'entree choisie (ex. "Tools / PC / Keyboard"),
//                     pour verifier la position avant d'agir (une appli qui a besoin du WiFi peut manquer
//                     du menu reel, ce qui decalerait un parcours purement au compte des touches)
//   ZAB SHOT          "SHOT n" puis les n octets de l'ecran (240 x 135, bleu, vert, rouge)
//   ZAB REBOOT
#pragma once

#include <Arduino.h>

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

#if ZAB_CAPTURE
namespace Pilot {

bool handle(const String& command);  // vrai si la commande est l'une des siennes
String wanted();                     // l'appli demandee par RUN, une seule fois ; "" sinon
bool whereRequested();                // vrai une seule fois si "ZAB WHERE" attend sa reponse
void answerWhere(const String& path); // envoie cette reponse (chemin du menu, voir main.cpp)

}  // namespace Pilot
#endif
