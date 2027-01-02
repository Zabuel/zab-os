// Le "ping" de sonar avec son echo, calcule au vol sur le coeur 0 : aucun fichier sur la carte,
// et seulement trois petits tampons en memoire.
#pragma once

namespace Sonar {

void play();     // joue une fois, sans attendre ; sans effet s'il sonne deja
// Un simple bip faible, sans echo, tres court : pour un appel repete pendant qu'un scan Bluetooth ou
// autre occupe deja le coeur 0 (calcule sur le coeur de l'ecran, a la meme priorite, pour ne le figer).
void beep();
void stop();     // coupe et attend la fin de la tache (play ou beep)
bool playing();

}  // namespace Sonar
