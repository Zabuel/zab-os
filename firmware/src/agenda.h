// L'agenda garde sur la carte : /zab/config/zab-calendar.json. L'application
// Calendar le modifie, et l'assistant le lit et y ajoute a la voix.
#pragma once

#include <Arduino.h>
#include <vector>

namespace Agenda {

// Alarme active, puis les delais avant le debut (aucun : a l'heure de debut)
constexpr uint8_t ALARM_ON = 1, ALARM_60 = 2, ALARM_30 = 4, ALARM_15 = 8, ALARM_5 = 16;

constexpr size_t MAX_NAME = 40, KEPT = 300;
constexpr size_t KEPT_AFTER_IMPORT = KEPT - 50;  // Google laisse de la place pour la saisie

struct Entry {
    uint32_t id;      // ne change jamais : pour une future synchronisation
    String name;
    int year, month, day;
    int minutes;      // heure en minutes depuis minuit, -1 sans heure
    bool yearly;      // revient chaque annee (anniversaire)
    bool google;      // importe de Google Agenda : remplace a chaque synchronisation
    // Les champs qui suivent valent 0 pour ce qui ne les renseigne pas (voix, Google, anciens fichiers)
    uint16_t span;    // jours entre le debut et la fin, 0 : le meme jour
    int16_t end;      // heure de fin en minutes, si minutes >= 0
    uint8_t alarm;    // ALARM_... ; 0 : pas d'alarme
};

// La carte doit etre montee. "ok" passe a false si le fichier n'a pas pu etre lu :
// il ne faut alors rien ecrire par-dessus
std::vector<Entry> load(bool* ok = nullptr);
bool save(const std::vector<Entry>& entries);  // false si l'ecriture echoue
bool add(Entry entry);                         // false si plein ou non ecrit
bool update(const Entry& entry);               // celui de meme "id" ; false si absent ou non ecrit
bool remove(uint32_t id);

// L'evenement commence ce jour-la (29 fevrier : le 28 les autres annees)
bool startsOn(const Entry& e, int year, int month, int day);
// Il a lieu ce jour-la, de son debut a sa fin
bool fallsOn(const Entry& e, int year, int month, int day);
// Jours d'ici sa prochaine date, negatif s'il est passe
long daysUntil(const Entry& e);

// Ce que l'assistant recoit : « id;AAAA-MM-JJ;HH:MM;0 ou 1;nom » par ligne,
// la saisie d'abord puis Google, les prochains en tete, sans depasser "limit"
// octets ; « #cut;date » dit a partir de quand il en manque. "ok" comme load()
String forAssistant(size_t limit, bool* ok = nullptr);
// « AAAA-MM-JJ;HH:MM;0 ou 1;nom » demande par l'assistant
bool addFromText(const String& text);

// Remplace les evenements Google par ceux de la reponse du PC, gardee dans "path".
// Renvoie leur nombre, -1 si la reponse est incomplete, -2 si la carte refuse.
// "omitted" recoit ceux qui n'ont pas tenu
int importGoogle(const char* path, int& omitted, void (*progress)(int done, int total));

}  // namespace Agenda
