// Pixel lit un article : le PC fabrique la voix morceau par morceau, une tache du coeur 0 la joue
// pendant que l'ecran reste a l'utilisateur.
#pragma once

#include <Arduino.h>

namespace NewsVoice {

enum class State { Idle, Loading, Speaking, Failed };

// "request" : ce que le PC doit lire (voir assistant-server/skills/article.py). La connexion Wi-Fi est
// deja faite. Faux (et "error" dit pourquoi) si la lecture ne peut pas commencer.
bool start(const String& request);
void stop();        // rend la main aussitot, la tache finit d'elle-meme
void wait();        // attend qu'elle ait fini : avant de quitter l'appli
State state();
bool busy();        // la tache tourne encore
const char* error();  // texte anglais a traduire, apres Failed ou un start() refuse

}  // namespace NewsVoice
