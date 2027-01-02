// Les listes a cocher, gardees dans un seul fichier de la carte (/zab/tasks/lists.txt). L'appli TaskList les
// gere, et l'assistant y tient la liste de courses.
#pragma once
#include <Arduino.h>
#include <vector>

namespace Tasks {

struct Item {
    String text;
    bool done;
};
struct List {
    String name;
    std::vector<Item> items;
};

constexpr int MAX_LISTS = 30, MAX_ITEMS = 100;

std::vector<List> load();
bool save(const std::vector<List>& lists);

// La liste de courses vue par l'assistant : un element par ligne, ceux deja coches precedes d'une coche
String shopping();
// Ce que l'assistant renvoie, dans la meme forme ; la liste est creee si besoin
bool setShopping(const String& lines);

}  // namespace Tasks
