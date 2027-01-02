// Ce que partagent les lecteurs (radio, MP3) : sortie audio, visualiseur,
// volume, luminosite et aide.
#pragma once

#include <Arduino.h>

#include "AudioOutputM5Speaker.h"

namespace Player {

constexpr uint16_t AMBER = 0xFD80, DIM = 0x3186, CYAN_UI = 0x365D;

extern AudioOutputM5Speaker out;  // une seule sortie pour toutes les applis
extern int volume;                // pourcentage
extern int brightness;            // pourcentage

// Reprend la couleur enregistree (la carte SD doit etre montee)
void loadColor();
void loadBrightness();
void stepColor();                 // couleur suivante, enregistree
bool multicolor();                // la derniere couleur : chaque rubrique du menu a la sienne
void setSection(int section);     // la rubrique ou l'on est, qui donne la couleur en multicolore
uint16_t sectionColor(int section);
void stepBrightness(bool more);  // de 10 en 10, appliquee et enregistree
void setupAudio();     // a appeler avant de lancer la tache audio
uint16_t color();      // couleur choisie avec C, lue par setupAudio
void applySettings();  // applique volume et luminosite

// Gain du preampli du micro (accordeur et memo), enregistre
int micGainDb();
void applyMicGain();           // apres chaque Mic.begin()
void stepMicGain(bool more);   // de 6 en 6 dB, de 0 a 30

// Zone du milieu : visualiseur (barres, onde ou couleurs) et messages. La
// couleur (touche C) et le style (touche V) sont gardes d'un demarrage a l'autre.
// Sa zone va de la ligne 62 a celle-ci (110 par defaut)
void setVisualizerBottom(int y);
void clearMiddle();
void updateVisualizer();
void drawMessage(const String& text, uint16_t color);
void stepStyle();  // style du visualiseur suivant (comme V), enregistre
// Montre au visualiseur des echantillons qui ne passent pas par "out" (micro)
void feedScope(const int16_t* mono, int count, uint32_t rate);

// Nom en grand entre "<" et ">", sous l'en-tete
void drawTitle(const String& name);
void drawVolume();  // en bas de l'ecran
void drawBrightness();

// Traite les touches communes. Renvoie 0 si la touche n'en est pas une, sinon
// la duree en ms pendant laquelle ne pas redessiner par-dessus (1 si aucune).
uint32_t handleCommonKey(char c);

// Aide a partir de la ligne "first" (ramenee dans les bornes et renvoyee).
// Quand tout ne tient pas, les fleches haut et bas font defiler.
int drawHelp(const char* const* lines, int count, int first, bool optHint = true,
             const char* title = "HELP");
// Fn + haut / bas ou Fn + - / + : le volume, dans les applis a son (les fleches seules y servent souvent
// a autre chose). setFnVolume l'active et renvoie l'etat precedent ; volumeKey prend la touche si elle
// regle le volume ; tickVolume efface la petite barre une fois lue
bool setFnVolume(bool on);
bool fnVolumeOn();
bool volumeKey(char code);
void tickVolume();
// Haut / bas sur la derniere aide affichee ; les autres touches sont ignorees
void scrollHelp(char c);
inline bool isPause(char c) { return c == 'p' || c == 'P' || c == ' '; }
inline bool isEscape(char c) { return c == '`' || c == '~'; }

// La police de l'ecran n'a pas les accents : on les retire
String plainText(const String& text);

}  // namespace Player
