// Explorateur de la carte SD, commun aux applis.
#pragma once

#include <Arduino.h>
#include <vector>

enum class Pick { Folder, File, Back, Menu };

// Fait parcourir l'arborescence a partir de "folder". Pick::Folder : "folder"
// est le dossier choisi ; Back (Del) et Menu (Esc) le laissent inchange.
// "extension" (".mp3", ou ".mp3 .flac") sert a compter les fichiers utilisables.
Pick pickFolder(String& folder, const char* extension);

// Meme parcours, pour choisir un fichier : "path" est celui a preselectionner, son
// dossier est ouvert. Pick::File : "path" est le fichier choisi.
Pick pickFile(String& path, const char* extension);

// Noms des fichiers d'un dossier ayant une de ces extensions, tries
std::vector<String> listFiles(const String& folder, const char* extension);

String joinPath(const String& folder, const String& name);
