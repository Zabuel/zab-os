// Calculs de dates et mise a l'heure, communs a Days Left et au Calendar.
#pragma once

#include <Arduino.h>
#include <time.h>

namespace Dates {

int monthDays(int year, int month);
// Numero du jour depuis une origine fixe : deux dates se soustraient
long dayNumber(int year, int month, int day);
tm today();
// L'heure est prise sur Internet une fois par demarrage ; sans reseau, celle gardee en memoire.
// "title" : nom de l'appli pour le message d'echec
bool readClock(const char* title);

}  // namespace Dates
