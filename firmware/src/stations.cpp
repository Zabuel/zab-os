#include "stations.h"

#include <ArduinoJson.h>
#include <SD.h>
#include <algorithm>

#include "player.h"
#include "storage.h"
#include "defaults.h"  // contenu des listes par defaut

namespace {

const char* DIR_PATH = ZAB_RADIO;
const char* PREFIX = "zab-radio-";
const char* SUFFIX = ".json";
constexpr size_t MAX_STATIONS = 80;

String path(const String& list) {
    return String(DIR_PATH) + "/" + PREFIX + list + SUFFIX;
}

bool before(const String& a, const String& b) {
    String left = a, right = b;
    left.toLowerCase();
    right.toLowerCase();
    return left < right;
}

// Ajoute les stations valables d'un tableau JSON
void collect(const JsonDocument& document, std::vector<Station>& stations) {
    for (JsonObjectConst entry : document.as<JsonArrayConst>()) {
        if (stations.size() >= MAX_STATIONS) break;
        Station station;
        station.name = Player::plainText(entry["name"] | "");
        station.name.trim();
        station.url = entry["url"] | "";
        station.url.trim();
        station.format = entry["format"] | "";
        station.format.toLowerCase();
        if (!station.name.isEmpty() && station.url.startsWith("http://")) {
            stations.push_back(station);
        }
    }
}

std::vector<String> find() {
    std::vector<String> lists;
    File dir = SD.open(DIR_PATH);
    if (!dir) return lists;
    for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
        String name = file.name();
        String lower = name;
        lower.toLowerCase();
        if (!file.isDirectory() && lower.startsWith(PREFIX) && lower.endsWith(SUFFIX)) {
            const int start = strlen(PREFIX);
            lists.push_back(name.substring(start, name.length() - strlen(SUFFIX)));
        }
        file.close();
    }
    std::sort(lists.begin(), lists.end(), before);
    return lists;
}

}  // namespace

std::vector<String> stationLists() {
    std::vector<String> lists = find();
    if (!lists.empty()) return lists;

    SD.mkdir(ZAB_ROOT);
    SD.mkdir(DIR_PATH);
    for (const DefaultList& d : DEFAULT_LISTS) {
        File file = SD.open(path(d.name), FILE_WRITE);
        if (file) file.print(d.content);
    }
    lists = find();
    // Sans carte SD : les listes par defaut restent utilisables
    if (lists.empty()) {
        for (const DefaultList& d : DEFAULT_LISTS) lists.push_back(d.name);
    }
    return lists;
}

std::vector<Station> loadStations(const String& list) {
    std::vector<Station> stations;
    JsonDocument document;
    File file = SD.open(path(list), FILE_READ);
    if (file) {
        // Les editeurs Windows ajoutent parfois un BOM, que JSON refuse
        if (file.peek() == 0xEF) file.seek(3);
        if (!deserializeJson(document, file)) collect(document, stations);
        file.close();
    }

    if (stations.empty()) {
        // Fichier absent, illisible ou sans station valable : liste integree
        const char* content = DEFAULT_LISTS[0].content;
        for (const DefaultList& d : DEFAULT_LISTS) {
            if (list == d.name) content = d.content;
        }
        if (!deserializeJson(document, content)) collect(document, stations);
    }
    std::sort(stations.begin(), stations.end(), [](const Station& a, const Station& b) {
        return before(a.name, b.name);
    });
    return stations;
}
