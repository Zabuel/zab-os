#include "CardputerWifi.h"

#include <ArduinoJson.h>
#include <SD.h>
#include <SPI.h>
#include <algorithm>
#include <esp_system.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>

namespace CardputerWifi {
namespace {

constexpr int PIN_SCK = 40, PIN_MISO = 39, PIN_MOSI = 14, PIN_CS = 12;

const char* ROOT_PATH = "/zab";
const char* DIR_PATH = "/zab/config";
// Prefixe "zab-" : un autre programme ne risque pas d'ecraser ces fichiers
const char* FILE_PATH = "/zab/config/zab-wifi.json";
const char* TMP_PATH = "/zab/config/zab-wifi.tmp";
const char* BAD_PATH = "/zab/config/zab-wifi.bad";
constexpr int FORMAT_VERSION = 1;

// Ne pas modifier : les mots de passe deja enregistres deviendraient illisibles.
const char* KEY_CONTEXT = "CardputerWifi/v1";
const char* CHECK_TEXT = "pin-ok";
constexpr uint32_t ITERATIONS = 20000;

constexpr size_t IV_LEN = 12, TAG_LEN = 16, SALT_LEN = 16, MAX_PLAIN = 64;

uint8_t sessionKey[32];
bool unlocked = false;
String preferred;  // reseau choisi par l'utilisateur

// Cle = PBKDF2(code PIN, sel aleatoire + identifiant de la puce + contexte).
// Le fichier n'est donc utilisable que sur ce Cardputer avec le bon code.
bool deriveKey(const String& pin, const uint8_t* fileSalt, uint32_t iterations,
               uint8_t key[32]) {
    uint8_t salt[SALT_LEN + 8 + 32] = {0};
    memcpy(salt, fileSalt, SALT_LEN);
    uint64_t chip = ESP.getEfuseMac();
    memcpy(salt + SALT_LEN, &chip, sizeof(chip));
    size_t contextLen = strlen(KEY_CONTEXT);
    memcpy(salt + SALT_LEN + sizeof(chip), KEY_CONTEXT, contextLen);

    mbedtls_md_context_t md;
    mbedtls_md_init(&md);
    bool ok =
        mbedtls_md_setup(&md, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) == 0 &&
        mbedtls_pkcs5_pbkdf2_hmac(
            &md, (const uint8_t*)pin.c_str(), pin.length(), salt,
            SALT_LEN + sizeof(chip) + contextLen, iterations, 32, key) == 0;
    mbedtls_md_free(&md);
    return ok;
}

String toHex(const uint8_t* data, size_t len) {
    static const char* digits = "0123456789abcdef";
    String out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; i++) {
        out += digits[data[i] >> 4];
        out += digits[data[i] & 0x0F];
    }
    return out;
}

int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// Renvoie le nombre d'octets decodes, ou -1 si invalide.
int fromHex(const char* hex, uint8_t* out, size_t maxLen) {
    if (!hex) return -1;
    size_t len = strlen(hex);
    if (len % 2 || len / 2 > maxLen) return -1;
    for (size_t i = 0; i < len / 2; i++) {
        int hi = hexValue(hex[2 * i]), lo = hexValue(hex[2 * i + 1]);
        if (hi < 0 || lo < 0) return -1;
        out[i] = (hi << 4) | lo;
    }
    return len / 2;
}

// AES-256-GCM. Le contexte (SSID) est authentifie : un mot de passe chiffre ne
// peut pas etre recopie sur un autre reseau.
bool encrypt(const uint8_t key[32], const String& context, const String& text,
             JsonObject out) {
    size_t len = text.length();
    if (len > MAX_PLAIN) return false;

    uint8_t iv[IV_LEN], tag[TAG_LEN], cipher[MAX_PLAIN];
    esp_fill_random(iv, IV_LEN);

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256) == 0 &&
              mbedtls_gcm_crypt_and_tag(
                  &gcm, MBEDTLS_GCM_ENCRYPT, len, iv, IV_LEN,
                  (const uint8_t*)context.c_str(), context.length(),
                  (const uint8_t*)text.c_str(), cipher, TAG_LEN, tag) == 0;
    mbedtls_gcm_free(&gcm);
    if (!ok) return false;

    out["iv"] = toHex(iv, IV_LEN);
    out["tag"] = toHex(tag, TAG_LEN);
    out["data"] = toHex(cipher, len);
    return true;
}

bool decrypt(const uint8_t key[32], const String& context, JsonObjectConst in,
             String& text) {
    uint8_t iv[IV_LEN], tag[TAG_LEN], cipher[MAX_PLAIN];
    uint8_t plain[MAX_PLAIN + 1];
    int len = fromHex(in["data"], cipher, MAX_PLAIN);
    if (len < 0 || fromHex(in["iv"], iv, IV_LEN) != (int)IV_LEN ||
        fromHex(in["tag"], tag, TAG_LEN) != (int)TAG_LEN) {
        return false;
    }

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256) == 0 &&
              mbedtls_gcm_auth_decrypt(
                  &gcm, len, iv, IV_LEN,
                  (const uint8_t*)context.c_str(), context.length(),
                  tag, TAG_LEN, cipher, plain) == 0;
    mbedtls_gcm_free(&gcm);
    if (!ok) return false;

    plain[len] = 0;
    text = (const char*)plain;
    return true;
}

bool readDocument(JsonDocument& doc) {
    // zab-wifi.tmp ne subsiste seul que si une ecriture a ete interrompue
    const char* path = SD.exists(FILE_PATH) ? FILE_PATH : TMP_PATH;
    if (!SD.exists(path)) return false;
    File file = SD.open(path, FILE_READ);
    if (!file) return false;
    DeserializationError error = deserializeJson(doc, file);
    file.close();
    return !error && doc["version"] == FORMAT_VERSION;
}

bool makeFolder() {
    if (!SD.exists(ROOT_PATH)) SD.mkdir(ROOT_PATH);
    return SD.exists(DIR_PATH) || SD.mkdir(DIR_PATH);
}

}  // namespace

bool beginSD() {
    SD.end();
    SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
    if (!SD.begin(PIN_CS, SPI, 25000000)) return false;
    return true;
}

namespace {

bool writeDocument(const JsonDocument& doc) {
    if (!makeFolder()) return false;

    File file = SD.open(TMP_PATH, FILE_WRITE);
    if (!file) return false;
    size_t expected = measureJsonPretty(doc);
    size_t written = serializeJsonPretty(doc, file);
    file.close();
    if (written != expected) return false;

    SD.remove(FILE_PATH);
    return SD.rename(TMP_PATH, FILE_PATH);
}

}  // namespace

bool hasPin() {
    JsonDocument doc;
    return readDocument(doc);
}

bool isUnlocked() { return unlocked; }

bool copyKey(uint8_t* out) {
    if (unlocked) memcpy(out, sessionKey, sizeof(sessionKey));
    return unlocked;
}

void restoreKey(const uint8_t* key) {
    memcpy(sessionKey, key, sizeof(sessionKey));
    unlocked = true;
}

bool createPin(const String& pin) {
    if (pin.length() < MIN_PIN) return false;
    // Ne jamais ecraser un fichier protege existant
    if (hasPin()) return false;

    // Le generateur aleatoire materiel n'est fiable que radio allumee
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);

    uint8_t salt[SALT_LEN], key[32];
    esp_fill_random(salt, SALT_LEN);
    if (!deriveKey(pin, salt, ITERATIONS, key)) return false;

    JsonDocument doc;
    doc["version"] = FORMAT_VERSION;
    doc["salt"] = toHex(salt, SALT_LEN);
    doc["iterations"] = ITERATIONS;
    if (!encrypt(key, KEY_CONTEXT, CHECK_TEXT, doc["check"].to<JsonObject>())) {
        return false;
    }
    doc["networks"].to<JsonArray>();

    // Fichier illisible : on le met de cote au lieu de l'ecraser
    if (SD.exists(FILE_PATH)) {
        SD.remove(BAD_PATH);
        if (!SD.rename(FILE_PATH, BAD_PATH)) return false;
    }
    if (!writeDocument(doc)) return false;

    memcpy(sessionKey, key, sizeof(key));
    unlocked = true;
    return true;
}

bool unlock(const String& pin) {
    JsonDocument doc;
    uint8_t salt[SALT_LEN], key[32];
    String check;
    if (!readDocument(doc) || fromHex(doc["salt"], salt, SALT_LEN) != (int)SALT_LEN ||
        !deriveKey(pin, salt, doc["iterations"] | ITERATIONS, key) ||
        !decrypt(key, KEY_CONTEXT, doc["check"], check) || check != CHECK_TEXT) {
        return false;
    }
    memcpy(sessionKey, key, sizeof(key));
    unlocked = true;
    return true;
}

bool changePin(const String& pin) {
    JsonDocument old;
    if (!unlocked || pin.length() < MIN_PIN || !readDocument(old)) return false;

    WiFi.persistent(false);
    if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);  // pour le generateur aleatoire

    uint8_t salt[SALT_LEN], key[32];
    esp_fill_random(salt, SALT_LEN);
    if (!deriveKey(pin, salt, ITERATIONS, key)) return false;

    JsonDocument doc;
    doc["version"] = FORMAT_VERSION;
    doc["salt"] = toHex(salt, SALT_LEN);
    doc["iterations"] = ITERATIONS;
    if (!encrypt(key, KEY_CONTEXT, CHECK_TEXT, doc["check"].to<JsonObject>())) return false;

    JsonArray list = doc["networks"].to<JsonArray>();
    for (JsonObjectConst other : old["networks"].as<JsonArrayConst>()) {
        JsonObject item = list.add<JsonObject>();
        item.set(other);
        const String ssid = other["ssid"] | "";
        String password;
        // Une entree deja illisible est recopiee telle quelle
        if (!decrypt(sessionKey, ssid, other["password"], password)) continue;
        if (!encrypt(key, ssid, password, item["password"].to<JsonObject>())) return false;
    }
    if (doc.overflowed() || !writeDocument(doc)) return false;

    memcpy(sessionKey, key, sizeof(key));
    return true;
}

bool erase() {
    unlocked = false;
    memset(sessionKey, 0, sizeof(sessionKey));
    SD.remove(TMP_PATH);
    return !SD.exists(FILE_PATH) || SD.remove(FILE_PATH);
}

std::vector<Network> load() {
    std::vector<Network> result;
    JsonDocument doc;
    if (!unlocked || !readDocument(doc)) return result;

    for (JsonObjectConst item : doc["networks"].as<JsonArrayConst>()) {
        Network net;
        net.ssid = item["ssid"] | "";
        if (net.ssid.isEmpty()) continue;
        // Entree alteree : ignoree
        if (!decrypt(sessionKey, net.ssid, item["password"], net.password)) continue;
        if (fromHex(item["bssid"] | "", net.bssid, 6) == 6) {
            net.channel = item["channel"] | 0;
        }
        net.ip = item["ip"] | "";
        net.gateway = item["gateway"] | "";
        net.mask = item["mask"] | "";
        net.dns = item["dns"] | "";
        result.push_back(net);
    }
    return result;
}

bool save(const Network& network) {
    JsonDocument old;
    if (!unlocked || !readDocument(old)) return false;

    JsonDocument doc;
    doc["version"] = FORMAT_VERSION;
    doc["salt"] = old["salt"];
    doc["iterations"] = old["iterations"];
    doc["check"] = old["check"];
    JsonArray list = doc["networks"].to<JsonArray>();

    JsonObject item = list.add<JsonObject>();
    item["ssid"] = network.ssid;
    if (!encrypt(sessionKey, network.ssid, network.password,
                 item["password"].to<JsonObject>())) {
        return false;
    }
    item["bssid"] = toHex(network.bssid, 6);
    item["channel"] = network.channel;
    item["ip"] = network.ip;
    item["gateway"] = network.gateway;
    item["mask"] = network.mask;
    item["dns"] = network.dns;

    // Les autres entrees sont recopiees telles quelles
    for (JsonObjectConst other : old["networks"].as<JsonArrayConst>()) {
        if (network.ssid != (other["ssid"] | "")) list.add(other);
    }
    return writeDocument(doc);
}

bool remove(const String& ssid) {
    JsonDocument old;
    if (!unlocked || !readDocument(old)) return false;

    JsonDocument doc;
    doc["version"] = FORMAT_VERSION;
    doc["salt"] = old["salt"];
    doc["iterations"] = old["iterations"];
    doc["check"] = old["check"];
    JsonArray list = doc["networks"].to<JsonArray>();
    for (JsonObjectConst other : old["networks"].as<JsonArrayConst>()) {
        if (ssid != (other["ssid"] | "")) list.add(other);
    }
    return writeDocument(doc);
}

bool connect(const String& ssid, const String& password, uint32_t timeoutMs,
             const uint8_t* bssid, uint8_t channel, CancelCallback cancelled) {
    WiFi.persistent(false);  // la carte SD est la seule memoire
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);
    WiFi.begin(ssid.c_str(), password.isEmpty() ? nullptr : password.c_str(),
               channel, bssid);

    uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        // Le SSID ecarte une connexion precedente pas encore fermee
        if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid &&
            WiFi.localIP() != IPAddress()) {
            return true;
        }
        if (cancelled && cancelled()) break;
        delay(20);
    }
    WiFi.disconnect();
    return false;
}

bool connectStored(const Network& net, CancelCallback cancelled) {
    // L'abandon doit valoir pour les deux essais
    bool stop = false;
    CancelCallback check = [&]() {
        stop = stop || (cancelled && cancelled());
        return stop;
    };
    // D'abord directement sur la borne connue (rapide), sinon recherche
    bool ok = net.channel && connect(net.ssid, net.password, 5000, net.bssid,
                                     net.channel, check);
    if (!ok && !stop) {
        ok = connect(net.ssid, net.password, 15000, nullptr, 0, check);
    }
    if (ok) save(current(net.password));
    return ok;
}

void setPreferred(const String& ssid) { preferred = ssid; }

bool connectSaved(ProgressCallback progress, CancelCallback cancelled) {
    const std::vector<Network> networks = load();
    if (networks.empty()) return false;

    // save() remet toujours le reseau qui vient de reussir en tete de liste : on le retente donc
    // directement en premier (sans l'etape de recherche complete, juste en dessous), et on ne relance
    // tout le reste que si cette tentative rapide echoue
    const Network& last = networks[0];
    if (progress) progress(last.ssid, Attempt::Testing);
    const bool quick = connectStored(last, cancelled);
    if (progress) progress(last.ssid, quick ? Attempt::Ok : Attempt::Fail);
    if (quick) return true;
    if (cancelled && cancelled()) return false;

    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);
    WiFi.scanNetworks(true);  // sans bloquer : l'ecran s'anime pendant la recherche
    int found = WiFi.scanComplete();
    bool abandoned = false;
    while (found == WIFI_SCAN_RUNNING) {
        if (cancelled && cancelled()) abandoned = true;
        delay(20);
        found = WiFi.scanComplete();
    }
    if (abandoned) {
        WiFi.scanDelete();
        return false;
    }

    // Signal de chaque reseau enregistre, 0 s'il n'est pas visible
    std::vector<std::pair<int, const Network*> > order;
    for (const Network& net : networks) {
        int best = 0;
        for (int i = 0; i < found; i++) {
            if (WiFi.SSID(i) == net.ssid && (!best || WiFi.RSSI(i) > best)) {
                best = WiFi.RSSI(i);
            }
        }
        order.push_back({best, &net});
    }
    WiFi.scanDelete();
    using Candidate = std::pair<int, const Network*>;
    std::stable_sort(order.begin(), order.end(),
                     [](const Candidate& a, const Candidate& b) {
        if (!a.first != !b.first) return a.first != 0;  // visibles d'abord
        const bool first = a.second->ssid == preferred;
        if (first != (b.second->ssid == preferred)) return first;
        if (!a.first) return false;
        return a.first > b.first;
    });

    bool stop = false;
    CancelCallback check = [&]() {
        stop = stop || (cancelled && cancelled());
        return stop;
    };
    for (const auto& entry : order) {
        const Network& net = *entry.second;
        if (check()) break;
        if (progress) progress(net.ssid, Attempt::Testing);
        bool ok;
        if (entry.first || found < 0) {
            ok = connectStored(net, check);
        } else {
            // Absent du scan (reseau masque ou manque) : un seul essai court
            ok = connect(net.ssid, net.password, 6000, nullptr, 0, check);
            if (ok) save(current(net.password));
        }
        if (progress) progress(net.ssid, ok ? Attempt::Ok : Attempt::Fail);
        if (ok) return true;
    }
    return false;
}

Network current(const String& password) {
    Network net;
    net.ssid = WiFi.SSID();
    net.password = password;
    if (const uint8_t* bssid = WiFi.BSSID()) {
        memcpy(net.bssid, bssid, 6);
        net.channel = WiFi.channel();
    }
    net.ip = WiFi.localIP().toString();
    net.gateway = WiFi.gatewayIP().toString();
    net.mask = WiFi.subnetMask().toString();
    net.dns = WiFi.dnsIP().toString();
    return net;
}

}  // namespace CardputerWifi
