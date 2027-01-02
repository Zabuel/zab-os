// Journal des plantages (/zab/log/crash.txt). Quand le firmware plante, la raison et la pile d'appels sont
// gardees dans la memoire qui survit au redemarrage, puis ecrites sur la carte au demarrage suivant.
#pragma once

namespace CrashLog {

void entering(const char* app);  // l'appli ouverte, pour savoir ou cela s'est produit ; "" : le menu
void save();                     // au demarrage, une fois la carte prete

}  // namespace CrashLog
