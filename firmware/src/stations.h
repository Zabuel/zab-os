// Listes de radios : un fichier /zab/radio/zab-radio-<liste>.json par theme, un
// tableau de {"name": ..., "url": ..., "format": "aac" ou "mp3"}. Sans "format",
// il est reconnu dans les donnees recues.
#pragma once

#include <Arduino.h>
#include <vector>

struct Station {
    String name;
    String url;
    String format;  // "aac", "mp3" ou vide
};

// Noms des listes presentes sur la carte ("france", "nova"...), tries. S'il n'y
// en a aucune, les listes par defaut sont creees.
std::vector<String> stationLists();

// Stations d'une liste, par ordre alphabetique. Jamais vide.
std::vector<Station> loadStations(const String& list);
