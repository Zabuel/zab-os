// Les applis Bluetooth (Modules > BLE) : Scanner et Radar, depuis lesquels on
// retrouve un tracker ou on lit un appareil.
// Le Cardputer n'a que du BLE (Bluetooth Low Energy), pas de Bluetooth "classique" : pas d'ecouteurs ni
// d'enceintes, mais tout ce qui annonce sa presence (trackers, capteurs, montres...) se voit sans
// connexion, passivement. Aucun module n'est necessaire : c'est la puce du Cardputer lui-meme (voir
// aussi hidble.cpp, qui s'en sert cote appareil connecte plutot que scanneur).
#include <M5Cardputer.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <algorithm>
#include <vector>

#include "apps.h"
#include "fonts_latin.h"
#include "hidlink.h"
#include "i18n.h"
#include "player.h"
#include "sonar.h"
#include "widgets.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace {

using namespace Player;
using namespace Widgets;

#define COUNT_OF(a) int(sizeof(a) / sizeof(a[0]))

constexpr uint16_t FAINT = 0x3186;
constexpr int MAX_DEVICES = 24, LISTED = 6, ROW = 18;
constexpr uint32_t FORGET_MS = 15000;  // pas revu depuis : on l'oublie (il a pu s'eloigner ou s'eteindre)

struct Device {
    String addr, name;
    esp_ble_addr_type_t type = BLE_ADDR_TYPE_PUBLIC;
    int rssi = -100;
    uint32_t seenAt = 0;
};

std::vector<Device> gDevices;
SemaphoreHandle_t gLock = nullptr;
bool gWanted = false;  // un ecran BLE est ouvert : on balaye pour lui
// Non vide pendant Find Tracker : la radio recoit toujours toutes les publicites alentour, mais on ne
// traite plus que celles de cet appareil (pas de verrou ni de liste a parcourir pour les autres), ce qui
// laisse plus de temps processeur au coeur 0 pendant que le son joue
String gFocusAddr;

SemaphoreHandle_t lock() {
    if (!gLock) gLock = xSemaphoreCreateMutex();
    return gLock;
}

// Un appareil vu ou revu ; appele depuis la tache Bluetooth, jamais depuis l'ecran
class Listener : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice device) override {
        const String addr = device.getAddress().toString().c_str();
        if (xSemaphoreTake(lock(), 0) != pdTRUE) return;  // occupe : cette publicite sera la suivante
        // gFocusAddr est aussi ecrit depuis l'ecran : le lire hors du verrou aurait pu le faire changer
        // de valeur en cours de lecture (plantage aleatoire, parfois visible bien plus tard ailleurs)
        if (gFocusAddr.length() && addr != gFocusAddr) {
            xSemaphoreGive(lock());
            return;  // pas l'appareil cherche : rien a faire
        }
        bool found = false;
        for (size_t i = 0; i < gDevices.size() && !found; i++) {
            if (gDevices[i].addr != addr) continue;
            // Moyenne mobile : le rssi brut saute de +-10 dB d'une publicite a l'autre, ce qui
            // faisait changer l'ordre de la liste triee par signal a chaque image
            gDevices[i].rssi = int(gDevices[i].rssi * 0.7f + device.getRSSI() * 0.3f);
            gDevices[i].seenAt = millis();
            if (device.haveName()) gDevices[i].name = device.getName().c_str();
            found = true;
        }
        if (!found) {
            Device d;
            d.addr = addr;
            d.type = device.getAddressType();
            d.rssi = device.getRSSI();
            d.seenAt = millis();
            if (device.haveName()) d.name = device.getName().c_str();
            if (int(gDevices.size()) < MAX_DEVICES) {
                gDevices.push_back(d);
            } else {  // la liste est pleine : on remplace le plus ancien
                size_t oldest = 0;
                for (size_t i = 1; i < gDevices.size(); i++) {
                    if (gDevices[i].seenAt < gDevices[oldest].seenAt) oldest = i;
                }
                gDevices[oldest] = d;
            }
        }
        xSemaphoreGive(lock());
    }
};

Listener gListener;

// Change l'appareil cible (ou l'enleve avec "") sous le meme verrou que la tache Bluetooth qui le lit
void setFocus(const String& addr) {
    if (xSemaphoreTake(lock(), portMAX_DELAY) != pdTRUE) return;
    gFocusAddr = addr;
    xSemaphoreGive(lock());
}

// La liste est ecrite par la tache Bluetooth : l'ecran n'en prend que des copies, faites sous le verrou
std::vector<Device> snapshot() {
    xSemaphoreTake(lock(), portMAX_DELAY);
    const std::vector<Device> copy = gDevices;
    xSemaphoreGive(lock());
    return copy;
}

Device deviceAt(int index) {
    Device copy;
    xSemaphoreTake(lock(), portMAX_DELAY);
    if (index >= 0 && index < int(gDevices.size())) copy = gDevices[index];
    xSemaphoreGive(lock());
    return copy;
}

// Une autre appli a rendu la memoire du Bluetooth : il ne revient qu'au redemarrage
volatile int gConnecting = 0;  // connexions de "Lire un appareil" encore en route

void needBluetooth() {
    if (BleLink::available()) return;
    CardputerWifi::showAndWait("Restart for Bluetooth", "Then open BLE first");
    ESP.restart();
}

#if ZAB_CAPTURE
// Quelques appareils factices : pas la peine de compter sur ce qui traine vraiment alentour pour une
// capture d'ecran reproductible
void startScan() {
    if (gWanted) return;
    gWanted = true;
    if (xSemaphoreTake(lock(), portMAX_DELAY) != pdTRUE) return;
    const uint32_t now = millis();
    gDevices.clear();
    Device a;
    a.addr = "3C:A5:49:11:22:33", a.name = "ZAB Tracker", a.type = BLE_ADDR_TYPE_RANDOM, a.rssi = -52, a.seenAt = now;
    gDevices.push_back(a);
    Device b;
    b.addr = "58:FB:84:44:55:66", b.name = "Galaxy Buds", b.type = BLE_ADDR_TYPE_PUBLIC, b.rssi = -68, b.seenAt = now;
    gDevices.push_back(b);
    Device c;
    c.addr = "E4:5F:01:77:88:99", c.type = BLE_ADDR_TYPE_RANDOM, c.rssi = -81, c.seenAt = now;
    gDevices.push_back(c);
    xSemaphoreGive(lock());
}

void stopScan() { gWanted = false; }

#else

void startScan() {
    if (gWanted) return;
    lock();  // cree le verrou avant que la tache Bluetooth ne s'en serve
    gWanted = true;
    // Comme les autres applis Bluetooth (keyboard.cpp, gamepad.cpp...) : la memoire compte, le
    // Cardputer n'a pas de PSRAM, et le wifi n'a rien a faire pendant un balayage BLE
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (!BLEDevice::getInitialized()) BLEDevice::init("ZAB-OS");
    BLEScan* scan = BLEDevice::getScan();
    scan->setAdvertisedDeviceCallbacks(&gListener, true);
    scan->setActiveScan(true);  // demande aussi le nom : plus d'appareils identifies
    scan->setInterval(100);
    scan->setWindow(45);  // moitie moins actif que le maximum : laisse de la place au coeur 0 pour le son
    // Duree 0 : balayage continu jusqu'a stop(), sans callback de fin a relancer depuis la tache
    // Bluetooth (un stop() depuis l'ecran pendant qu'un relancement est en cours a deja plante)
    scan->start(0, nullptr, false);
}

void stopScan() {
    gWanted = false;
    if (BLEDevice::getInitialized()) BLEDevice::getScan()->stop();
}

#endif

// Enleve les appareils plus revus depuis FORGET_MS, et trie du signal le plus fort au plus faible ;
// pas plus de deux fois par seconde, sinon la liste se remelange en permanence d'une image a l'autre
void groom() {
    static uint32_t groomedAt = 0;
    if (millis() - groomedAt < 500) return;
    groomedAt = millis();
    if (xSemaphoreTake(lock(), portMAX_DELAY) != pdTRUE) return;
    const uint32_t now = millis();
#if ZAB_CAPTURE
    for (Device& d : gDevices) d.seenAt = now;  // les appareils factices ne doivent jamais se faire oublier
#else
    gDevices.erase(std::remove_if(gDevices.begin(), gDevices.end(),
                                   [&](const Device& d) { return now - d.seenAt > FORGET_MS; }),
                   gDevices.end());
#endif
    std::sort(gDevices.begin(), gDevices.end(), [](const Device& a, const Device& b) { return a.rssi > b.rssi; });
    xSemaphoreGive(lock());
    // La bibliotheque BLE garde elle-meme une copie de chaque appareil vu, pour toute la duree du
    // balayage continu : sans ce menage elle grossit sans fin et finit par fragmenter le tas (ecran qui
    // se remet a scintiller). On garde deja notre propre liste (gDevices) : celle-ci ne sert a rien.
    if (gWanted) BLEDevice::getScan()->clearResults();
}

// Le niveau de signal, de 0 a 4 barres
int level(int rssi) { return constrain((rssi + 95) / 15, 0, 4); }

void bars(lgfx::LovyanGFX& g, int x, int y, int lv, uint16_t ink) {
    for (int i = 0; i < 4; i++) {
        const int h = 3 + i * 3;
        g.fillRect(x + i * 5, y + 12 - h, 3, h, i < lv ? ink : FAINT);
    }
}

String shownName(const Device& d) { return d.name.length() ? d.name : String(tr("(No name)")); }

// Ecran entier sans scintillement, comme les autres applis
template <class Draw>
void page(const char* title, const String& right, Draw draw) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        drawHeader(title, right);
        draw(lcd, CardputerWifi::dx(), CardputerWifi::dy());
        lcd.setFont(&Fonts::small);
    });
}

// Aide jusqu'a Fn + Aa ou Del ; faux : Esc, on quitte l'appli
bool help(const char* const* lines, int count) {
    drawHelp(lines, count, 0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return true;
        for (char c : keys.word) {
            if (isEscape(c)) return false;
            if (c == CardputerWifi::HELP_KEY) return true;
            scrollHelp(c);
        }
        delay(10);
    }
}

// Deplace "selected" dans une liste de "count" ; renvoie vrai si ca a change
bool moveSelection(int& selected, int count, char c) {
    if (!count || (c != ';' && c != '.')) return false;
    selected = (selected + count + (c == '.' ? 1 : -1)) % count;
    return true;
}

void runBleScanInternal();
void runBleTrackerFinderInternal(Device device);
void runBleReadInternal(Device device);

// Menu partage par le Scanner et le Radar : Entree sur un appareil propose de le trouver ou le lire
void openFindOrRead(Device picked) {
    static const char* const ACTIONS[] = {N_("Find it"), N_("Read it")};
    std::vector<String> items;
    for (const char* a : ACTIONS) items.push_back(tr(a));
    const int choice = CardputerWifi::selectFromList(shownName(picked), items);
    if (choice == 0) runBleTrackerFinderInternal(picked);
    else if (choice == 1) {
        stopScan();  // se connecter pendant un balayage rend la pile instable
        runBleReadInternal(picked);
    }
    startScan();  // la liste reprend au retour
}

// ================================================================== Scanner BLE

void runBleScanInternal() {
    static const char* const LINES[] = {"Passive scan, nothing is sent", "Up / Down : Select",
                                        "Sorted by signal strength", "Enter : Find it or read it", "Del : Back"};
    needBluetooth();
    openApp();
    startScan();
    int selected = 0, first = 0;
    uint32_t drawnAt = 0;
    while (true) {
        groom();
        const int count = gDevices.size();
        selected = constrain(selected, 0, max(0, count - 1));
        first = max(0, max(min(first, selected), selected - LISTED + 1));
        if (millis() - drawnAt > 250) {
            drawnAt = millis();
            page("SCANNER BLE", count ? String(count) : String(), [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                if (!count) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString(tr("Searching..."), 120 + ox, 66 + oy);
                    return;
                }
                if (xSemaphoreTake(lock(), portMAX_DELAY) != pdTRUE) return;
                for (int row = 0; row < LISTED && first + row < count; row++) {
                    const int i = first + row, y = 24 + row * ROW;
                    const Device& d = gDevices[i];
                    const bool chosen = i == selected;
                    if (chosen) lcd.fillRect(4 + ox, y + oy, 232, ROW - 1, color());
                    lcd.setTextColor(chosen ? BLACK : (d.name.length() ? WHITE : DARKGREY));
                    String name = shownName(d);
                    while (lcd.textWidth(name) > 120) name.remove(name.length() - 1);
                    lcd.drawString(name, 10 + ox, y + 4 + oy);
                    bars(lcd, 150 + ox, y + 3 + oy, level(d.rssi), chosen ? BLACK : WHITE);
                    lcd.setTextColor(chosen ? BLACK : DARKGREY);
                    lcd.drawRightString(String(d.rssi) + " dBm", 230 + ox, y + 4 + oy);
                }
                xSemaphoreGive(lock());
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        if (keys.enter && count) {
            openFindOrRead(deviceAt(selected));  // copie : le vecteur peut changer pendant le choix
            drawnAt = 0;
        }
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (moveSelection(selected, count, c)) drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES));
        }
        if (quit) break;
        delay(10);
    }
    stopScan();
}

// ================================================================== Radar BLE

void runBleRadarInternal() {
    static const char* const LINES[] = {"The angle means nothing", "Only the distance does, and roughly",
                                        "Up / Down : Select", "Enter : Find it or read it", "Del : Back",
                                        "Fn + Up / Down, - / + : Volume"};
    needBluetooth();
    openApp();
    startScan();
    int selected = 0;
    uint32_t drawnAt = 0;
    while (true) {
        groom();
        const int count = gDevices.size();
        selected = constrain(selected, 0, max(0, count - 1));
        if (millis() - drawnAt > 200) {
            drawnAt = millis();
            const String right = count ? shownName(deviceAt(selected)) : String();
            page("RADAR BLE", right, [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                const int cx = 120 + ox, cy = 78 + oy;  // au milieu de l'ecran
                for (int r = 16; r <= 48; r += 16) lcd.drawCircle(cx, cy, r, FAINT);
                lcd.fillCircle(cx, cy, 3, WHITE);
                if (xSemaphoreTake(lock(), portMAX_DELAY) == pdTRUE) {
                    for (int i = 0; i < count; i++) {
                        const Device& d = gDevices[i];
                        // Angle stable par appareil (juste pour les repartir), distance = force du signal
                        const uint32_t hash = d.addr.length() ? uint8_t(d.addr[0]) * 131u + uint8_t(d.addr[1]) * 17u : i;
                        const float angle = (hash % 360) * DEG_TO_RAD;
                        const float r = 10 + (1.0f - constrain((d.rssi + 95) / 60.0f, 0.0f, 1.0f)) * 46;
                        const int bx = cx + r * sinf(angle), by = cy - r * cosf(angle);
                        const bool chosen = i == selected;
                        if (chosen) lcd.drawCircle(bx, by, 7, color());
                        lcd.fillCircle(bx, by, 4, chosen ? color() : WHITE);
                    }
                    xSemaphoreGive(lock());
                }
                if (!count) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString(tr("Searching..."), 120 + ox, 66 + oy);
                }
                lcd.setTextColor(DARKGREY);
                lcd.drawString(" 1 m", cx - 7 + ox, cy + 9 + oy);
                lcd.drawString(" 5 m", cx + 9 + ox, cy + 25 + oy);
                lcd.drawString("20 m", cx + 25 + ox, cy + 41 + oy);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        if (keys.enter && count) {
            openFindOrRead(deviceAt(selected));  // copie : le vecteur peut changer pendant le choix
            drawnAt = 0;
        }
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (moveSelection(selected, count, c)) drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES));
        }
        if (quit) break;
        delay(10);
    }
    stopScan();
}

// ================================================================== Trouver un tracker

void runBleTrackerFinderInternal(Device device) {
    static const char* const LINES[] = {"The gauge and the beep", "speed up as you get closer",
                                        "Up / Down : Other device", "Del : Back",
                                        "Fn + Up / Down, - / + : Volume"};
    openApp();
    // Liste figee des appareils deja vus, pour Haut/Bas : pas la peine de continuer a tous les suivre en
    // direct pour changer de cible, un appareil a peu de chances de disparaitre en quelques secondes
    const std::vector<Device> others = snapshot();
    int selected = 0;
    for (size_t i = 0; i < others.size(); i++) {
        if (others[i].addr == device.addr) selected = i;
    }
    setFocus(device.addr);  // seul celui-la est encore traite : plus de place pour le son
    startScan();
    uint32_t drawnAt = 0, beepAt = 0;
    while (true) {
        groom();
        bool found = false;
        xSemaphoreTake(lock(), portMAX_DELAY);
        for (const Device& seen : gDevices) {
            if (seen.addr == device.addr) device = seen, found = true;
        }
        xSemaphoreGive(lock());
        const float prox = constrain((device.rssi + 95) / 55.0f, 0.0f, 1.0f);  // 0 : tres loin, 1 : tout pres
        if (found && millis() - beepAt > (uint32_t)(150 + (1.0f - prox) * 1350)) {
            beepAt = millis();
            Sonar::beep();
        }
        if (millis() - drawnAt > 150) {
            drawnAt = millis();
            page("FIND TRACKER", shownName(device), [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                const int cx = 62 + ox, cy = 78 + oy;
                lcd.drawCircle(cx, cy, 46, FAINT);
                lcd.drawCircle(cx, cy, 40, FAINT);
                // drawCentreString cale le haut du texte sur y, pas son milieu : passer par le datum
                // du centre pour vraiment centrer verticalement dans le cercle
                lcd.setTextDatum(middle_center);
                if (found) {
                    lcd.fillArc(cx, cy, 46, 40, 135, 135 + prox * 270, color());
                    lcd.setFont(&Fonts::bold12);
                    lcd.setTextColor(WHITE);
                    lcd.drawString(String(int(prox * 100)) + " %", cx, cy);
                    lcd.setFont(&Fonts::small);
                } else {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawString(tr("Not found"), cx, cy);
                }
                lcd.setTextDatum(top_left);
                // Haut-parleur : boitier, pavillon, deux ondes
                const int hx = 180 + ox, hy = 55 + oy;
                lcd.fillRect(hx - 16, hy - 5, 6, 10, WHITE);
                lcd.fillTriangle(hx - 10, hy - 5, hx - 10, hy + 5, hx + 6, hy - 12, WHITE);
                lcd.fillTriangle(hx - 10, hy + 5, hx + 6, hy - 12, hx + 6, hy + 12, WHITE);
                if (found) {
                    for (int i = 0, r = 8; i < 2; i++, r += 6) {
                        lcd.fillArc(hx + 8, hy, r, r - 2, -35, 35, i == 0 ? color() : FAINT);
                    }
                    lcd.setTextColor(color());
                    lcd.drawCentreString(tr(prox > 0.8f ? N_("Very close") : prox > 0.4f ? N_("Close") : N_("Far")), hx,
                                         hy + 35);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        const int count = others.size();
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (moveSelection(selected, count, c)) {
                device = others[selected];
                setFocus(device.addr);
                drawnAt = 0;
            } else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES));
        }
        if (quit) break;
        delay(10);
    }
    setFocus("");
    Sonar::stop();
    stopScan();
}

// ================================================================== Lire un appareil

// Essaie de lire une caracteristique standard ; "ok" dit si elle existe et se lit
String readable(BLERemoteService* service, uint16_t uuid, bool& ok) {
    ok = false;
    if (!service) return "";
    BLERemoteCharacteristic* c = service->getCharacteristic(BLEUUID(uuid));  // la version uint16_t de la bibliotheque est declaree mais pas definie
    if (!c || !c->canRead()) return "";
    ok = true;
    return c->readValue().c_str();
}

// La connexion (ConnectJob::run) tourne dans sa propre tache : un appareil qui capte mal peut la faire
// attendre plusieurs dizaines de secondes, et l'ecran doit rester reactif a Del pendant ce temps.
struct ConnectJob {
    BLEAddress addr;
    esp_ble_addr_type_t type;
    String nameFallback;
    std::vector<std::pair<String, String>> rows;
    volatile bool done, abandoned;
    ConnectJob(BLEAddress a, esp_ble_addr_type_t t, String n) : addr(a), type(t), nameFallback(n), done(false), abandoned(false) {}
};

void runConnectJob(void* arg) {
    gConnecting++;
    ConnectJob* job = static_cast<ConnectJob*>(arg);
    if (!BLEDevice::getInitialized()) BLEDevice::init("ZAB-OS");
    BLEClient* client = BLEDevice::createClient();
    const bool connected = client->connect(job->addr, job->type);
    job->rows.push_back({tr("Connection"), tr(connected ? N_("OK") : N_("Failed"))});
    if (connected) {
        bool ok;
        String value = readable(client->getService((uint16_t)0x1800), 0x2A00, ok);
        job->rows.push_back({tr("Name"), ok && value.length() ? value : job->nameFallback});
        BLERemoteService* info = client->getService((uint16_t)0x180A);
        value = readable(info, 0x2A29, ok);
        if (ok) job->rows.push_back({tr("Manufacturer"), value});
        value = readable(info, 0x2A24, ok);
        if (ok) job->rows.push_back({tr("Model"), value});
        value = readable(info, 0x2A25, ok);
        if (ok) job->rows.push_back({tr("Serial number"), value});
        BLERemoteService* batteryService = client->getService((uint16_t)0x180F);
        BLERemoteCharacteristic* battery = batteryService ? batteryService->getCharacteristic(BLEUUID((uint16_t)0x2A19)) : nullptr;
        if (battery && battery->canRead()) job->rows.push_back({tr("Battery level"), String(battery->readUInt8()) + " %"});
        if (job->rows.size() == 1) job->rows.push_back({"", tr("Nothing readable without pairing")});
        client->disconnect();
        // La deconnexion se termine plus tard, dans la tache Bluetooth, qui se sert encore de "client" :
        // le detruire tout de suite faisait planter l'appli au hasard
        for (int i = 0; i < 300 && client->isConnected(); i++) vTaskDelay(pdMS_TO_TICKS(10));
    }
    vTaskDelay(pdMS_TO_TICKS(100));
    if (!client->isConnected()) delete client;  // toujours connecte : mieux vaut le garder que planter
    // Si l'ecran a abandonne l'attente (Del), plus personne d'autre ne touchera au job : a nous de le liberer
    if (job->abandoned) delete job;
    else job->done = true;
    gConnecting--;
    vTaskDelete(nullptr);
}

void runBleReadInternal(Device device) {
    static const char* const LINES[] = {"Only what the device allows", "without pairing : often little",
                                        "Up / Down : Scroll", "Del : Cancel, then back"};
    openApp();
    page("READ DEVICE", shownName(device), [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
        lcd.setTextColor(DARKGREY);
        lcd.drawCentreString(tr("Connecting..."), 120 + ox, 66 + oy);
    });

    ConnectJob* job = new ConnectJob{BLEAddress(std::string(device.addr.c_str())), device.type, shownName(device)};
    xTaskCreatePinnedToCore(runConnectJob, "bleconnect", 6144, job, 1, nullptr, APP_CPU_NUM);

    bool cancelled = false;
    uint32_t cancelledAt = 0;
    while (!job->done) {
        if (!cancelled) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.del) {
                // Coupe la connexion en cours au niveau radio : ca debloque le connect() de la tache
                esp_bd_addr_t addr;
                memcpy(&addr, job->addr.getNative(), sizeof(addr));
                esp_ble_gap_disconnect(addr);
                cancelled = true;
                cancelledAt = millis();
            }
        } else if (millis() - cancelledAt > 1500) {
            break;  // la tache finira toute seule et se liberera elle-meme ; on ne l'attend pas plus longtemps
        }
        delay(10);
    }
    if (cancelled) {
        if (job->done) delete job;
        else job->abandoned = true;
        return;
    }
    std::vector<std::pair<String, String>> rows = job->rows;
    delete job;

    int first = 0;
    bool quit = false;
    while (!quit) {
        const int count = rows.size();
        // Pas de nom ici : il est deja rappele dans la ligne "Nom :" ci-dessous (si l'appareil a repondu)
        page("READ DEVICE", "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
            for (int row = 0; row < LISTED && first + row < count; row++) {
                const int i = first + row, y = 24 + row * ROW;
                lcd.setTextColor(DARKGREY);
                lcd.drawString(rows[i].first, 10 + ox, y + 4 + oy);
                lcd.setTextColor(WHITE);
                lcd.drawRightString(rows[i].second, 230 + ox, y + 4 + oy);
            }
        });
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if ((c == '.' || c == ';') && count > LISTED) {
                first = constrain(first + (c == '.' ? 1 : -1), 0, max(0, count - LISTED));
            } else if (c == CardputerWifi::HELP_KEY) {
                quit = !help(LINES, COUNT_OF(LINES));
            }
        }
        delay(10);
    }
}

// En quittant : le Bluetooth est eteint, ce qui rend sa memoire au Wi-Fi et aux autres applis
void closeBluetooth() {
    for (int i = 0; i < 500 && gConnecting; i++) delay(10);  // une connexion abandonnee finit d'abord
    if (!gConnecting && BLEDevice::getInitialized()) BLEDevice::deinit(false);
}

}  // namespace

void runBleScan() {
    runBleScanInternal();
    closeBluetooth();
}

void runBleRadar() {
    runBleRadarInternal();
    closeBluetooth();
}
