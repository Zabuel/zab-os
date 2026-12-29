// L'agenda garde sur la carte : /zab/config/zab-calendar.json. L'application
// Calendar le modifie, et l'assistant le lit et y ajoute a la voix.
#pragma once

#include <Arduino.h>
#include <vector>

namespace Agenda {

constexpr size_t MAX_NAME = 40, KEPT = 100;

struct Entry {
    uint32_t id;      // ne change jamais : pour une future synchronisation
    String name;
    int year, month, day;
    int minutes;      // heure en minutes depuis minuit, -1 sans heure
    bool yearly;      // revient chaque annee (anniversaire)
};

std::vector<Entry> load();                     // la carte doit etre montee
bool save(const std::vector<Entry>& entries);  // false si l'ecriture echoue
bool add(Entry entry);                         // false si plein ou non ecrit
bool remove(uint32_t id);

// La date ou l'evenement tombe cette annee-la (29 fevrier : le 28 sinon)
bool fallsOn(const Entry& e, int year, int month, int day);
// Jours d'ici sa prochaine date, negatif s'il est passe
long daysUntil(const Entry& e);

// Ce que l'assistant recoit : « id;AAAA-MM-JJ;HH:MM;0 ou 1;nom » par ligne,
// les prochains d'abord, sans depasser "limit" octets
String forAssistant(size_t limit);
// « AAAA-MM-JJ;HH:MM;0 ou 1;nom » demande par l'assistant
bool addFromText(const String& text);

}  // namespace Agenda
