// Appli "Wi-Fi Setup" : reseaux enregistres, suppression, scan, test et code PIN.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <algorithm>

#include "apps.h"
#include "i18n.h"

using CardputerWifi::Keys;
using CardputerWifi::Network;
using CardputerWifi::readKeys;
using CardputerWifi::selectFromList;
using CardputerWifi::showAndWait;

namespace {

constexpr int ROW_H = 17;
constexpr size_t MAX_PASSWORD = 63;
constexpr size_t SSID_WIDTH = 24;

struct AccessPoint {
    String ssid;
    int rssi;
    bool open;
};

auto& lcd = M5Cardputer.Display;

void title(const String& text) {
    lcd.fillScreen(BLACK);
    lcd.setTextColor(CardputerWifi::accentColor(), BLACK);
    lcd.drawString(tr(text.c_str()), 4, 0);
    lcd.setTextColor(WHITE, BLACK);
}

void line(int row, const String& text) {
    lcd.drawString(text, 4, 22 + row * ROW_H);
}

void hint(const String& text) {
    lcd.setTextColor(DARKGREY, BLACK);
    lcd.drawString(tr(text.c_str()), 4, lcd.height() - 16);
    lcd.setTextColor(WHITE, BLACK);
}

void message(const String& heading, const String& detail) {
    title(heading);
    line(1, detail);
}

int bars(int rssi) {
    if (rssi >= -55) return 4;
    if (rssi >= -67) return 3;
    if (rssi >= -75) return 2;
    return 1;
}

void drawBars(int x, int y, int level) {
    for (int i = 0; i < 4; i++) {
        int h = 8 + i * 6;
        lcd.fillRect(x + i * 14, y + 26 - h, 10, h, i < level ? GREEN : DARKGREY);
    }
}

// IP et signal de la connexion en cours, jusqu'a Entree
void statusScreen() {
    uint32_t drawn = 0;
    while (true) {
        if (!drawn || millis() - drawn > 3000) {
            bool connected = WiFi.status() == WL_CONNECTED;
            title(connected ? N_("Connected") : N_("Not connected"));
            if (connected) {
                line(0, WiFi.SSID());
                line(1, "IP : " + WiFi.localIP().toString());
                drawBars(4, 68, bars(WiFi.RSSI()));
                lcd.drawString(String(WiFi.RSSI()) + " dBm", 70, 78);
            }
            hint(N_("Enter : menu"));
            drawn = millis();
        }
        const Keys keys = readKeys();
        if (keys.enter || keys.esc) return;
        delay(10);
    }
}

// Carte SD presente et code saisi (la carte a pu etre inseree apres coup)
bool storageReady() {
    if (CardputerWifi::isUnlocked() && CardputerWifi::hasPin()) return true;
    // Carte retiree puis remise : il faut la remonter
    if (CardputerWifi::beginSD() && CardputerWifi::promptUnlock() &&
        CardputerWifi::hasPin()) {
        return true;
    }
    if (!CardputerWifi::escaped()) showAndWait("No SD card", "Insert a card");
    return false;
}

// Liste des reseaux enregistres. Renvoie l'indice choisi ou -1.
int chooseStored(const String& heading, std::vector<Network>& networks,
                 int selected) {
    if (CardputerWifi::escaped() || !storageReady()) return -1;
    networks = CardputerWifi::load();
    if (networks.empty()) {
        showAndWait(heading, "No saved network");
        return -1;
    }
    std::vector<String> names;
    for (const Network& net : networks) {
        names.push_back(net.ssid.substring(0, SSID_WIDTH));
    }
    return selectFromList(heading, names, selected);
}

void storedWifi() {
    std::vector<Network> networks;
    int selected = 0;
    while ((selected = chooseStored(N_("Stored Wi-Fi"), networks, selected)) >= 0) {
        const Network& net = networks[selected];
        message(N_("Connecting..."), net.ssid);
        hint(N_("Del : cancel"));
        if (CardputerWifi::connectStored(net, []() {
                const Keys keys = readKeys();
                return keys.del || keys.esc;
            })) {
            statusScreen();
            return;
        }
        if (!CardputerWifi::escaped()) showAndWait("Connection failed", net.ssid);
    }
}

void removeWifi() {
    std::vector<Network> networks;
    int selected = 0;
    while ((selected = chooseStored(N_("Remove Wi-Fi"), networks, selected)) >= 0) {
        const String ssid = networks[selected].ssid;
        message(N_("Remove this network?"), ssid);
        hint(N_("Enter : remove  Del : cancel"));
        while (true) {
            Keys keys = readKeys();
            if (keys.del || keys.esc) break;
            if (keys.enter) {
                if (!CardputerWifi::remove(ssid)) {
                    showAndWait("Cannot remove", "Check the SD card");
                }
                break;
            }
            delay(10);
        }
    }
}

std::vector<AccessPoint> scan() {
    message(N_("Scanning..."), "");
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    // Une connexion etablie est conservee pendant le scan
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect();
        delay(100);
    }
    int found = WiFi.scanNetworks();

    std::vector<AccessPoint> result;
    for (int i = 0; i < found; i++) {
        AccessPoint ap{WiFi.SSID(i), WiFi.RSSI(i),
                       WiFi.encryptionType(i) == WIFI_AUTH_OPEN};
        if (ap.ssid.isEmpty()) continue;
        // Une seule ligne par nom de reseau (repeteurs, box maillees)
        bool known = false;
        for (AccessPoint& other : result) {
            if (other.ssid == ap.ssid) {
                if (ap.rssi > other.rssi) other = ap;
                known = true;
                break;
            }
        }
        if (!known) result.push_back(ap);
    }
    WiFi.scanDelete();

    std::sort(result.begin(), result.end(),
              [](const AccessPoint& a, const AccessPoint& b) {
                  return a.rssi > b.rssi;
              });
    return result;
}

// Essai des reseaux enregistres, l'un apres l'autre
void connectionTest() {
    if (!storageReady()) return;
    if (CardputerWifi::load().empty()) {
        showAndWait("Connection test", "No saved network");
        return;
    }
    WiFi.disconnect();  // pour que le test parte de zero
    if (CardputerWifi::autoConnect()) statusScreen();
    else showAndWait("Connection test", "Not connected");
}

// Saisie du mot de passe. Renvoie false si l'utilisateur revient en arriere.
bool enterPassword(const String& ssid, String& password) {
    bool hidden = false;
    bool redraw = true;
    while (true) {
        if (redraw) {
            title(ssid);
            line(0, tr("Password : "));
            String shown = password;
            if (hidden) {
                for (size_t i = 0; i < shown.length(); i++) shown.setCharAt(i, '*');
            }
            // 24 caracteres par ligne
            for (size_t i = 0, row = 1; i < shown.length(); i += 24, row++) {
                line(row, shown.substring(i, i + 24));
            }
            hint(N_("Enter : OK  Tab : hide  Del : back"));
            redraw = false;
        }
        Keys keys = readKeys();
        if (keys.esc) return false;
        if (keys.enter && !password.isEmpty()) return true;
        if (keys.tab) {
            hidden = !hidden;
            redraw = true;
        }
        if (keys.del) {
            if (password.isEmpty()) return false;
            password.remove(password.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (c >= ' ' && password.length() < MAX_PASSWORD) {
                password += c;
                redraw = true;
            }
        }
        delay(10);
    }
}

// Connexion a un reseau scanne, puis enregistrement. Renvoie true si connecte.
bool addNetwork(const AccessPoint& ap) {
    String password;
    while (true) {
        if (!ap.open && !enterPassword(ap.ssid, password)) return false;
        message(N_("Connecting..."), ap.ssid);
        if (CardputerWifi::connect(ap.ssid, password)) break;
        showAndWait("Connection failed", "Wrong password or weak signal?");
        if (ap.open) return false;
    }

    const Network network = CardputerWifi::current(password);
    bool saved = CardputerWifi::save(network) ||
                 (storageReady() && CardputerWifi::save(network));
    if (!saved) showAndWait("Connected, NOT saved", "Check the SD card");
    statusScreen();
    return true;
}

void changePin() {
    if (!CardputerWifi::beginSD()) {
        showAndWait("No SD card", "Insert a card");
        return;
    }
    CardputerWifi::promptChangePin();
}

void scanWifi() {
    std::vector<AccessPoint> found = scan();
    int selected = 0;
    while (true) {
        std::vector<String> items;
        for (const AccessPoint& ap : found) {
            items.push_back(ap.ssid.substring(0, 22) + (ap.open ? tr(" (open)") : ""));
        }
        items.push_back(tr("[Scan again]"));
        selected = selectFromList(String(tr("Scan Wi-Fi")) + " (" + String(found.size()) + ")", items,
                                  selected);
        if (selected < 0) return;
        if (selected == (int)found.size()) {
            found = scan();
            selected = 0;
        } else if (addNetwork(found[selected]) || CardputerWifi::escaped()) {
            return;
        }
    }
}

}  // namespace

namespace {

// atStart : ouvert au lancement faute de connexion ; on en sort des qu'elle est etablie
void setupMenu(bool atStart) {
    CardputerWifi::clearEscape();
    int selected = 0;
    while (!CardputerWifi::escaped() && !(atStart && WiFi.status() == WL_CONNECTED)) {
        const String heading = atStart ? String(tr("Wi-Fi - Esc : local mode"))
                               : WiFi.status() == WL_CONNECTED
                                   ? "Wi-Fi - " + WiFi.SSID().substring(0, 20)
                                   : String(tr("Wi-Fi - not connected"));
        const int choice = selectFromList(
            heading, {tr("Connection test"), tr("Stored Wi-Fi"), tr("Remove Wi-Fi"), tr("Scan Wi-Fi"), tr("Change PIN")},
            selected);
        if (choice < 0) return;
        selected = choice;
        switch (choice) {
            case 0: connectionTest(); break;
            case 1: storedWifi(); break;
            case 2: removeWifi(); break;
            case 3: scanWifi(); break;
            case 4: changePin(); break;
        }
    }
}

}  // namespace

void runWifiSetup() { setupMenu(false); }
void setupWifiAtStart() { setupMenu(true); }
