// zab-os : le menu des applis du Cardputer, en tuiles. Le WiFi est connecte au lancement ; sans lui (mode
// local), les applis declarees "online" sont cachees
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <vector>

#include "apps.h"
#include "seriallink.h"
#include "usbport.h"
#include "config.h"
#include "hidlink.h"
#include "icons.h"
#include "fonts_latin.h"
#include "i18n.h"
#include "player.h"
#include "screenshot.h"

namespace {

// Une entree du menu : une appli (run) ou un dossier (items)
struct Node {
    const char* name;
    Icon icon;
    void (*run)();
    Node* items;
    int count;
    int selected;  // choix retenu dans le dossier
    bool wifi;     // l'appli ne sert a rien sans WiFi
};

template <int N>
constexpr Node folder(const char* name, Icon icon, Node (&items)[N]) {
    return {name, icon, nullptr, items, N, 0, false};
}

// Chaque appli se declare ici : app() marche sans WiFi, online() en a besoin
constexpr Node app(const char* name, Icon icon, void (*run)()) {
    return {name, icon, run, nullptr, 0, 0, false};
}

constexpr Node online(const char* name, Icon icon, void (*run)()) {
    return {name, icon, run, nullptr, 0, 0, true};
}

void assistantHub();  // l'assistant, et les applis qu'il ouvre

void chooseLanguage() {
    const std::vector<String> names(I18n::NAMES, I18n::NAMES + I18n::COUNT);
    const int choice = CardputerWifi::selectFromList(N_("Language"), names, I18n::lang());
    if (choice >= 0) I18n::set(I18n::Lang(choice));
}

Node PLAYER[] = {
    online("Web Radio", radioIcon, [] { if (ensureWifi()) runWebRadio(); }),
    app("Music Player", musicIcon, runMusicPlayer),
};
Node AUDIO_TOOLS[] = {
    app("Voice Memo", memoIcon, runVoiceMemo),
    app("Sound Meter", meterIcon, runSoundMeter),
    app("Morse", morseIcon, runMorse),
};
Node FUN[] = {
    app("Sound Box", soundboxIcon, runSoundBox),
    app("Moo Box", mooIcon, runMooBox),
};
Node GUITAR[] = {
    app("Guitar Tuner", tunerIcon, runTuner),
    app("Metronome", metronomeIcon, runMetronome),
};
Node RELAXATION[] = {
    app("Relax", relaxIcon, runRelax),
    app("Car Travel", carIcon, runCarTravel),
    app("Fireworks", fireworksIcon, runFireworks),
};
Node AUDIO[] = {
    folder("Player", playerFolderIcon, PLAYER),
    folder("Tools", audioToolsFolderIcon, AUDIO_TOOLS),
    folder("Fun", funFolderIcon, FUN),
    folder("Guitar", guitarFolderIcon, GUITAR),
    folder("Relaxation", relaxFolderIcon, RELAXATION),
};
Node PC[] = {
    app("Keyboard", keyboardIcon, runKeyboard),
    app("Air Mouse", mouseIcon, runAirMouse),
    app("ShortCut", shortcutIcon, runShortCut),
    app("Gamepad", gamepadIcon, runGamepad),
};
Node TOOLS[] = {
    app("Spirit Level", levelIcon, runSpiritLevel),
    app("TV Remote", remoteIcon, runRemote),
    folder("PC", pcFolderIcon, PC),
    app("QR Code", qrIcon, runQrCode),
    app("Notepad", notepadIcon, runNotepad),
    app("Calculator", calculatorIcon, runCalculator),
    app("Converter", converterIcon, runConverter),
};
Node GAME[] = {
    app("Dice", diceIcon, runDice),
    app("PassBomb", bombIcon, runPassBomb),
    app("Marble Maze", mazeIcon, runMarbleMaze),
    app("Tightrope", ropeIcon, runTightrope),
    app("Brick Breaker", bricksIcon, runBricks),
    app("Echo", echoIcon, runEcho),
    app("Vocalize", vocalizeIcon, runVocalize),
    app("Reflex Duel", duelIcon, runReflexDuel),
    app("Word Rain", rainIcon, runWordRain),
};
Node CLOCK[] = {
    app("Alarm", alarmIcon, runAlarm),
    app("Countdown", countdownIcon, runCountdown),
    app("Stopwatch", stopwatchIcon, runStopwatch),
    app("Pomodoro", pomodoroIcon, runPomodoro),
    online("World Clock", globeIcon, [] { if (ensureWifi()) runWorldClock(); }),
    app("Days Left", daysIcon, runDaysLeft),
    app("Calendar", calendarIcon, runCalendar),
};
Node SETTINGS[] = {
    app("Language", languageIcon, chooseLanguage),
    app("Wi-Fi Setup", wifiIcon, runWifiSetup),
    online("Wi-Fi Transfer", transferIcon, [] { if (ensureWifi()) runTransfer(); }),
    app("USB Drive", usbIcon, runUsbDrive),
    app("Charge", chargeIcon, runCharge),
};
Node SERVICE[] = {
    online("Weather", weatherIcon, [] { if (ensureWifi()) runWeather(); }),
};
Node TOP[] = {
    folder("Audio", audioFolderIcon, AUDIO),
    online("Assistant", assistantIcon, assistantHub),
    folder("Tools", toolsFolderIcon, TOOLS),
    folder("Clock", clockFolderIcon, CLOCK),
    folder("Game", gameFolderIcon, GAME),
    folder("System", settingsFolderIcon, SETTINGS),
    folder("Service", serviceFolderIcon, SERVICE),
};
Node ROOT = folder("ZAB-OS", nullptr, TOP);

// L'appli de ce nom, ou qu'elle soit dans le menu
Node* findApp(Node& node, const char* name) {
    if (node.run && !strcmp(node.name, name)) return &node;
    for (int i = 0; i < node.count; i++) {
        if (Node* found = findApp(node.items[i], name)) return found;
    }
    return nullptr;
}

// Le bluetooth n'est garde que pour les applis qui s'en servent
void launch(void (*run)()) {
    if (run != runKeyboard && run != runAirMouse && run != runGamepad && run != runShortCut) BleLink::release();
    run();
}

// Certaines applis redemarrent le Cardputer en sortant (USB) : la memoire RTC
// survit a ce redemarrage, pas a une extinction. Celles qui redemarrent pour
// activer le bluetooth, a l'ouverture, menent au menu comme elles le demandent
constexpr uint32_t BACK_TO_ASSISTANT = 0x5AB0A551;
RTC_NOINIT_ATTR uint32_t comeBack;

// Ouverte a la voix, une appli quittee revient a l'assistant ; lui revient au menu
void assistantHub() {
    while (ensureWifi()) {
        appArgs = "";
        const char* wanted = runAssistant();
        if (!wanted) return;
        String name = wanted;  // « Alarm;420 » : le nom puis ce qu'on lui demande
        const int split = name.indexOf(';');
        const String args = split > 0 ? name.substring(split + 1) : String();
        if (split > 0) name.remove(split);
        Node* found = findApp(ROOT, name.c_str());
        if (!found || found->run == assistantHub) continue;
        comeBack = BACK_TO_ASSISTANT;
        appArgs = args;
        launch(found->run);
        appArgs = "";
        comeBack = 0;
        BleLink::release();  // l'assistant a besoin de toute la memoire
    }
}

// Dossiers ouverts, de la racine au courant
constexpr int MAX_DEPTH = 4;
Node* path[MAX_DEPTH] = {&ROOT};
int depth = 0;

Node& current() { return *path[depth]; }
Node& chosen() { return current().items[current().selected]; }

bool localMode = false;  // lance sans WiFi : les applis "online" sont cachees

// Une connexion obtenue depuis (Wi-Fi Setup) met fin au mode local
bool offline() {
    if (localMode && WiFi.status() == WL_CONNECTED) localMode = false;
    return localMode;
}

bool shown(const Node& node) {
    if (!offline()) return true;
    for (int i = 0; i < node.count; i++) {
        if (shown(node.items[i])) return true;  // un dossier : s'il lui reste quelque chose
    }
    return !node.items && !node.wifi;
}

// Les entrees montrees du dossier courant ; le choix passe sur l'une d'elles
std::vector<int> listed() {
    std::vector<int> found;
    for (int i = 0; i < current().count; i++) {
        if (shown(current().items[i])) found.push_back(i);
    }
    for (int i : found) {
        if (i >= current().selected) {
            current().selected = i;
            return found;
        }
    }
    if (!found.empty()) current().selected = found.back();
    return found;
}

int place(const std::vector<int>& entries) {
    return std::find(entries.begin(), entries.end(), current().selected) - entries.begin();
}

// A trois entrees ou plus, le menu boucle ; en dessous il s'arrete aux bouts,
// pour ne pas montrer deux fois la meme tuile
bool loops(const std::vector<int>& entries) { return entries.size() >= 3; }

// Trois tuiles, celle du milieu etant choisie
constexpr int PITCH = 80, SIDE = 68;
constexpr int BAND_Y = 34, BAND_H = SIDE;  // zone qui glisse
constexpr int NAME_Y = 112;

// "shift" decale les tuiles pendant le glissement
void drawTiles(lgfx::LGFXBase& g, int top, int shift) {
    const uint16_t tint = Player::color();
    g.fillRect(0, top, 240, BAND_H, BLACK);
    const std::vector<int> entries = listed();
    const int count = entries.size(), at = place(entries);
    for (int k = -2; k <= 2; k++) {
        const int x = 120 + k * PITCH + shift;
        if (x < -PITCH / 2 || x > 240 + PITCH / 2) continue;
        const int index = at + k;
        if (!count || (!loops(entries) && (index < 0 || index >= count))) continue;
        const Node& node = current().items[entries[(index % count + count) % count]];
        const bool centre = abs(x - 120) < PITCH / 2;
        const uint16_t paper = centre ? tint : BLACK;
        g.fillRoundRect(x - SIDE / 2, top, SIDE, SIDE, 10, paper);
        if (!centre) g.drawRoundRect(x - SIDE / 2, top, SIDE, SIDE, 10, tint);
        node.icon(g, x, top + SIDE / 2, centre ? BLACK : tint, paper);
        if (node.items) {  // fleche vers le bas : un dossier
            const int bottom = top + SIDE;
            g.fillTriangle(x - 5, bottom - 7, x + 5, bottom - 7, x, bottom - 2, centre ? BLACK : tint);
        }
    }
}

// Nom du choix, seul sur la ligne du bas
void drawName() {
    CardputerWifi::buffered(0, NAME_Y, 240, 135 - NAME_Y, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int top = NAME_Y + CardputerWifi::dy();
        lcd.fillRect(0, top, 240, 135 - NAME_Y, BLACK);
        lcd.setFont(&Fonts::bold9);
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(tr(chosen().name), 120, top);
        if (chosen().wifi) {  // petites barres apres le nom : cette appli a besoin du WiFi
            const int x = 126 + lcd.textWidth(tr(chosen().name)) / 2;
            for (int i = 0; i < 3; i++) lcd.fillRect(x + i * 4, top + 11 - i * 3, 3, 4 + i * 3, DARKGREY);
        }
        lcd.setFont(&Fonts::small);
    });
}

// Prend un instant la place du nom
void drawBrightnessLine() {
    CardputerWifi::buffered(0, NAME_Y, 240, 135 - NAME_Y, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int top = NAME_Y + CardputerWifi::dy();
        lcd.fillRect(0, top, 240, 135 - NAME_Y, BLACK);
        lcd.setTextColor(WHITE);
        lcd.drawString(tr("Brightness"), 24, top + 2);
        lcd.drawRightString(String(Player::brightness) + " %", 216, top + 2);
        lcd.fillRect(100, top + 6, 76, 7, 0x3186);
        lcd.fillRect(100, top + 6, Player::brightness * 76 / 100, 7, Player::color());
    });
}

// Aide du menu, jusqu'a H, Del ou Esc
void showHelp() {
    static const char* const LINES[] = {
        "Left / Right : Choose",
        "Enter : Open or launch",
        "Down : Open a folder",
        "Up : Go back",
        "Del : Go back",
        "- / = : Brightness",
        "C : Change the color",
        "G0 : Screenshot",
        "Esc : First level",
    };
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return;
        for (char c : keys.word) {
            if (c == 'h' || c == 'H' || Player::isEscape(c)) return;
            Player::scrollHelp(c);
        }
        delay(10);
    }
}

// Dessine dans une image puis l'affiche d'un coup, pour ne pas scintiller. Elle
// est liberee aussitot : les applis ont besoin de toute la memoire.
void showTiles(int step) {
    auto& lcd = M5Cardputer.Display;
    M5Canvas canvas(&lcd);
    canvas.setColorDepth(16);
    if (!canvas.createSprite(240, BAND_H)) {
        drawTiles(lcd, BAND_Y, 0);
        return;
    }
    // step : +1 vers la droite, -1 vers la gauche, 0 sans glissement
    constexpr int FRAMES = 7;
    for (int frame = step ? 1 : FRAMES; frame <= FRAMES; frame++) {
        const int left = FRAMES - frame;
        drawTiles(canvas, 0, step * PITCH * left * left / (FRAMES * FRAMES));
        canvas.pushSprite(0, BAND_Y);
        if (step) delay(12);
    }
    canvas.deleteSprite();
}

// Niveau en %, -1 si inconnu. Relu de temps en temps : la mesure tremble
int batteryLevel() {
    static int level = -1;
    static uint32_t readAt = 0;
    if (level < 0 || millis() - readAt > 10000) {
        readAt = millis();
        level = M5Cardputer.Power.getBatteryLevel();
    }
    return level;
}

void drawMenu() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(Player::color());
    String title = depth ? "" : ROOT.name;
    for (int i = 1; i <= depth; i++) title += String(i > 1 ? " > " : "") + tr(path[i]->name);
    if (!depth && offline()) title += tr(" : local");
    lcd.drawString(title, 8, 2);
    if (batteryLevel() >= 0) {  // la place permet ici le chiffre
        lcd.setTextColor(DARKGREY);
        lcd.drawRightString(String(batteryLevel()) + " %", 184, 2);
    }
    drawWifiIcon();
    lcd.drawFastHLine(0, 20, 240, 0x3186);
    listed();  // le choix doit etre montre avant d'ecrire son nom
    drawName();
    showTiles(0);
}

}  // namespace

String appArgs;

bool ensureWifi() {
    CardputerWifi::clearEscape();
    const bool card = CardputerWifi::beginSD();
    if (WiFi.status() == WL_CONNECTED) {
        WiFi.setSleep(false);  // la veille du wifi hache les flux
        return true;
    }
    if (!card) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return false;
    }
    if (!CardputerWifi::hasPin() || !CardputerWifi::promptUnlock(false) ||
        CardputerWifi::load().empty()) {
        if (!CardputerWifi::escaped()) {
            CardputerWifi::showAndWait("No saved network", "Run Wi-Fi Setup first");
        }
        return false;
    }
    CardputerWifi::setPreferred(Config::getString("wifi", ""));
    if (!CardputerWifi::autoConnect()) {  // ecran "Testing [SSID]..."
        if (!CardputerWifi::escaped()) CardputerWifi::showAndWait("Wi-Fi", "Not connected");
        return false;
    }
    WiFi.setSleep(false);
    return true;
}

// Au lancement : le code PIN une fois, et le WiFi est connecte pour toutes les applis. Sans connexion, on
// propose sa configuration ; la quitter (Esc) ouvre le menu en mode local
void startWifi() {
    CardputerWifi::clearEscape();
    localMode = true;  // jusqu'a preuve du contraire : la connexion l'annule
    if (!CardputerWifi::beginSD()) return;
    // Le PC doit pouvoir lire la carte pendant ces ecrans (verification d'une installation)
    CardputerWifi::setIdle([] { SerialLink::poll(); });
    if (!CardputerWifi::hasPin()) {
        setupWifiAtStart();
    } else if (CardputerWifi::promptUnlock(false, N_("Enter : OK    Esc : Skip"))) {
        // Aucun reseau, ou aucun qui reponde : on le regle, ou on passe en local
        if (CardputerWifi::load().empty() || !CardputerWifi::autoConnect()) setupWifiAtStart();
    }
    CardputerWifi::setIdle(nullptr);
    CardputerWifi::clearEscape();
}

// zab-os redemarre parfois de lui-meme (USB, bluetooth) : la cle passe par la memoire RTC, jamais par la
// flash ni la carte, et en est effacee au lancement suivant. Une extinction la perd : le code est redemande
constexpr uint32_t OWN_RESTART = 0x5AB0B007, WITH_KEY = 0x5AB0CE11;
RTC_NOINIT_ATTR uint32_t ownRestart;
RTC_NOINIT_ATTR uint8_t keptKey[32];
RTC_NOINIT_ATTR uint8_t keptLocal;

void keepSession() {  // appele par ESP.restart()
    ownRestart = CardputerWifi::copyKey(keptKey) ? WITH_KEY : OWN_RESTART;
    keptLocal = localMode;
}

// Vrai si zab-os vient de redemarrer de lui-meme : rien a redemander
bool resumeSession() {
    const bool own = esp_reset_reason() == ESP_RST_SW && (ownRestart == OWN_RESTART || ownRestart == WITH_KEY);
    if (own && ownRestart == WITH_KEY) CardputerWifi::restoreKey(keptKey);
    if (own) localMode = keptLocal == 1;
    ownRestart = 0;
    volatile uint8_t* wipe = keptKey;
    for (size_t i = 0; i < sizeof(keptKey); i++) wipe[i] = 0;
    return own;
}

void chooseWifi() {
    const std::vector<CardputerWifi::Network> networks = CardputerWifi::load();
    if (networks.empty()) {
        CardputerWifi::showAndWait("No saved network", "Run Wi-Fi Setup first");
        return;
    }
    const String before = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String();
    std::vector<String> names;
    int selected = 0;
    for (const CardputerWifi::Network& net : networks) {
        if (net.ssid == before) selected = names.size();
        names.push_back(net.ssid);
    }
    const int choice = CardputerWifi::selectFromList("Wi-Fi networks", names, selected);
    if (choice < 0) return;

    const CardputerWifi::Network& wanted = networks[choice];
    const auto connectTo = [](const CardputerWifi::Network& net) {
        auto& lcd = M5Cardputer.Display;
        lcd.fillScreen(BLACK);
        lcd.setTextColor(Player::color());
        lcd.drawString(tr("Connecting..."), 4, 0);
        lcd.setTextColor(WHITE);
        lcd.drawString(net.ssid, 4, 40);
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr("Del : cancel"), 4, 119);
        return CardputerWifi::connectStored(net, []() {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            return keys.del || keys.esc;
        });
    };
    if (wanted.ssid == before || connectTo(wanted)) {
        CardputerWifi::setPreferred(wanted.ssid);
        Config::set("wifi", wanted.ssid);
    } else {
        if (!CardputerWifi::escaped()) {
            CardputerWifi::showAndWait("Wi-Fi : not connected", wanted.ssid);
        }
        // Retour au reseau precedent
        for (const CardputerWifi::Network& net : networks) {
            if (net.ssid == before) connectTo(net);
        }
    }
    WiFi.setSleep(false);
}

// Pile a gauche des barres du wifi, rouge quand elle est presque vide
void drawBatteryIcon(int32_t tint) {
    const int level = batteryLevel();
    if (level < 0) return;
    auto& g = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy();  // image composee par bandes
    const uint16_t ink = tint >= 0 ? tint : level <= 15 ? RED : WHITE;
    const uint16_t edge = tint >= 0 ? tint : DARKGREY;
    g.drawRect(190 + x, 4 + y, 20, 10, edge);
    g.fillRect(210 + x, 7 + y, 2, 4, edge);
    g.fillRect(192 + x, 6 + y, 16, 6, BLACK);
    g.fillRect(192 + x, 6 + y, max(1, min(level, 100) * 16 / 100), 6, ink);
}

void drawWifiIcon(int32_t tint) {
    drawBatteryIcon(tint);
    int level = 0;
    if (WiFi.status() == WL_CONNECTED) {
        const int rssi = WiFi.RSSI();
        level = rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -75 ? 2 : 1;
    }
    for (int i = 0; i < 4; i++) {
        CardputerWifi::gfx().fillRect(216 + i * 5 + CardputerWifi::dx(), 13 - i * 3 + CardputerWifi::dy(), 3, 3 + i * 3,
                                     i < level ? (tint >= 0 ? tint : WHITE) : (tint >= 0 ? BLACK : 0x3186));
    }
}

void setup() {
    M5Cardputer.begin(M5.config(), true);
    esp_register_shutdown_handler(keepSession);
    SerialLink::begin();
    Screenshot::begin();
    CardputerWifi::setAlways(Screenshot::poll);
    CardputerWifi::setLandscape();
    CardputerWifi::setTranslator(tr);
    CardputerWifi::setUiFont(&Fonts::small);
    M5Cardputer.Display.setFont(&Fonts::small);
    if (CardputerWifi::beginSD()) {
        I18n::load();
        Player::loadColor();
        Player::loadBrightness();
        CardputerWifi::setPreferred(Config::getString("wifi", ""));
    }
    M5Cardputer.Display.setBrightness(Player::brightness * 255 / 100);
}

void loop() {
    static bool redraw = true;
    static bool first = true;
    if (first) {
        first = false;
        const bool back = esp_reset_reason() == ESP_RST_SW && comeBack == BACK_TO_ASSISTANT && restartedOnExit();
        comeBack = 0;
        const bool again = resumeSession();
        if (back) launch(assistantHub);
        else if (!again) startWifi();
    }
    SerialLink::poll();  // le PC lit ou ecrit la carte SD
    static uint32_t shownUntil = 0;  // fin d'affichage de la luminosite
    if (redraw) {
        drawMenu();
        redraw = false;
        shownUntil = 0;
    }
    CardputerWifi::Keys keys = CardputerWifi::readKeys();
    bool open = keys.enter, down = false, back = keys.del, top = keys.esc;
    for (char c : keys.word) {
        if (c == '.') down = true;
        if (c == ';') back = true;
        if (Player::isEscape(c)) top = true;
        if (c == '-' || c == '=') {
            Player::stepBrightness(c == '=');
            drawBrightnessLine();
            shownUntil = millis() + 1200;
        }
        if (c == 'c' || c == 'C') {
            Player::stepColor();
            drawMenu();
            shownUntil = 0;
        }
        if (c == 'h' || c == 'H') {
            showHelp();
            redraw = true;
            return;
        }
        if (c != ',' && c != '/') continue;
        const int step = c == '/' ? 1 : -1;
        const std::vector<int> entries = listed();
        const int count = entries.size(), next = place(entries) + step;
        if (!count || (!loops(entries) && (next < 0 || next >= count))) continue;
        shownUntil = 0;
        current().selected = entries[(next + count) % count];
        drawName();
        showTiles(step);
    }
    if (shownUntil && millis() > shownUntil) {
        shownUntil = 0;
        drawName();
    }
    if (top && depth) {
        depth = 0;
        redraw = true;
    } else if (back && depth) {
        depth--;
        redraw = true;
    } else if ((open || down) && chosen().items && depth + 1 < MAX_DEPTH) {
        path[depth + 1] = &chosen();
        depth++;
        redraw = true;
    } else if (open && chosen().run) {
        launch(chosen().run);
        redraw = true;
    }
    delay(10);
}
