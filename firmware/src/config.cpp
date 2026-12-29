#include "config.h"

#include <ArduinoJson.h>
#include <SD.h>

#include "storage.h"

namespace Config {

namespace {

const char* FILE_PATH = ZAB_CONFIG "/zab-os.json";
const char* TEMP_PATH = ZAB_CONFIG "/zab-os.tmp";

// Fichier absent ou illisible : document vide
void load(JsonDocument& document) {
    File file = SD.open(FILE_PATH, FILE_READ);
    if (!file) file = SD.open(TEMP_PATH, FILE_READ);  // ecriture interrompue
    if (!file) return;
    if (deserializeJson(document, file)) document.clear();
    file.close();
}

// Ecrit a cote puis remplace : une coupure ne perd pas les reglages
void save(const JsonDocument& document) {
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(TEMP_PATH, FILE_WRITE);
    if (!file) return;
    const bool written = serializeJsonPretty(document, file) == measureJsonPretty(document);
    file.close();
    if (!written) return;
    SD.remove(FILE_PATH);
    SD.rename(TEMP_PATH, FILE_PATH);
}

template <typename T>
void store(const char* key, const T& value) {
    JsonDocument document;
    load(document);
    document[key] = value;
    save(document);
}

}  // namespace

String getString(const char* key, const String& fallback) {
    JsonDocument document;
    load(document);
    return document[key] | fallback;
}

int getInt(const char* key, int fallback) {
    JsonDocument document;
    load(document);
    return document[key] | fallback;
}

void set(const char* key, const String& value) { store(key, value); }
void set(const char* key, int value) { store(key, value); }

}  // namespace Config
