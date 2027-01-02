// zab-os : le menu des applis du Cardputer, en tuiles. Le WiFi est connecte au lancement ; sans lui (mode
// local), les applis declarees "online" sont cachees
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <vector>

#include "appflags.h"
#include "reminders.h"
#include <esp32-hal-bt.h>
#include "apps.h"
#include "background.h"
#include "seriallink.h"
#include "usbport.h"
#include "config.h"
#include "crashlog.h"
#include "pilot.h"
#include "hidlink.h"
#include "icons.h"
#include "fonts_latin.h"
#include "i18n.h"
#include "player.h"
#include "splash.h"
#include "widgets.h"
#include "screenshot.h"
#include "wallpaper.h"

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

// Drapeaux de 24 x 15 pixels
template <class G>
void drawFlag(G& lcd, I18n::Lang lang, int x, int y) {
    constexpr int W = 24, H = 15;
    switch (lang) {
        case I18n::FR:
            lcd.fillRect(x, y, 8, H, 0x0235);
            lcd.fillRect(x + 8, y, 8, H, WHITE);
            lcd.fillRect(x + 16, y, 8, H, 0xE8E6);
            break;
        case I18n::ES:
            lcd.fillRect(x, y, W, H, 0xC866);
            lcd.fillRect(x, y + 4, W, 7, 0xFE20);
            lcd.fillRect(x + 5, y + 5, 3, 5, 0xC866);
            break;
        case I18n::DE:
            lcd.fillRect(x, y, W, 5, 0x2104);
            lcd.fillRect(x, y + 5, W, 5, 0xD800);
            lcd.fillRect(x, y + 10, W, 5, 0xFE60);
            break;
        case I18n::JA:
            lcd.fillRect(x, y, W, H, WHITE);
            lcd.fillCircle(x + W / 2, y + H / 2, 4, 0xB806);
            break;
        default:  // anglais : l'Union Jack
            lcd.fillRect(x, y, W, H, 0x010D);
            for (int d = -1; d <= 1; d++) {
                lcd.drawLine(x, y + 1 + d, x + W - 1, y + H - 2 + d, WHITE);
                lcd.drawLine(x, y + H - 2 + d, x + W - 1, y + 1 + d, WHITE);
            }
            lcd.drawLine(x, y, x + W - 1, y + H - 1, 0xC884);
            lcd.drawLine(x, y + H - 1, x + W - 1, y, 0xC884);
            lcd.fillRect(x + 9, y, 6, H, WHITE);
            lcd.fillRect(x, y + 5, W, 5, WHITE);
            lcd.fillRect(x + 10, y, 4, H, 0xC884);
            lcd.fillRect(x, y + 6, W, 3, 0xC884);
            break;
    }
    lcd.drawRect(x - 1, y - 1, W + 2, H + 2, 0x52AA);
}

void chooseLanguage() {
    constexpr int ROW = 22, TOP = 23;
    int selected = I18n::lang();
    bool redraw = true;
    for (;;) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int y = CardputerWifi::dy();
                lcd.fillRect(0, y, 240, 135, BLACK);
                Widgets::drawHeader("Language", "");
                for (int i = 0; i < I18n::COUNT; i++) {
                    const int top = TOP + i * ROW + y;
                    if (i == selected) lcd.fillRoundRect(4, top, 232, ROW - 1, 4, Player::DIM);
                    drawFlag(lcd, I18n::Lang(i), 12, top + 3);
                    lcd.setTextColor(i == selected ? Player::color() : WHITE);
                    lcd.drawString(I18n::NAMES[i], 50, top + 3);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.esc) return;
        if (keys.enter) break;
        for (char c : keys.word) {
            if (c == ';') selected = (selected + I18n::COUNT - 1) % I18n::COUNT;
            else if (c == '.') selected = (selected + 1) % I18n::COUNT;
            else continue;
            redraw = true;
        }
        delay(10);
    }
    I18n::set(I18n::Lang(selected));
}

// Le fond d'ecran du menu : on le voit tel qu'il sera, derriere des tuiles
void chooseWallpaper() {
    int selected = Wallpaper::current();
    bool redraw = true;
    for (;;) {
        if (redraw) {
            redraw = false;
            const auto draw = [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int y = CardputerWifi::dy();
                const uint16_t tint = Player::color();
                Wallpaper::paint(lcd, 0, 135, y, selected);
                lcd.setFont(&Fonts::small);
                lcd.setTextColor(tint);
                lcd.drawString(tr("Wallpaper"), 8, 2 + y);
                lcd.drawFastHLine(0, 20 + y, 240, 0x3186);
                for (int k = -1; k <= 1; k++) {
                    const int x = 120 + k * 80;
                    const uint16_t paper = k ? BLACK : tint;
                    lcd.fillRoundRect(x - 34, 34 + y, 68, 68, 10, paper);
                    if (k) lcd.drawRoundRect(x - 34, 34 + y, 68, 68, 10, tint);
                    wallpaperIcon(lcd, x, 68 + y, k ? tint : BLACK, paper);
                }
                lcd.setFont(&Fonts::bold9);
                const String name = String("< ") + tr(Wallpaper::name(selected)) + " >";
                lcd.setTextColor(BLACK);
                lcd.drawCentreString(name, 121, 113 + y);
                lcd.setTextColor(WHITE);
                lcd.drawCentreString(name, 120, 112 + y);
                lcd.setFont(&Fonts::small);
            };
            // en trois bandes : une image de tout l'ecran ne tient pas toujours en memoire
            for (int top = 0; top < 135; top += 45) CardputerWifi::buffered(0, top, 240, 45, draw);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.esc) return;
        if (keys.enter) break;
        for (char c : keys.word) {
            if (c == ',' || c == ';') selected = (selected + Wallpaper::COUNT - 1) % Wallpaper::COUNT;
            else if (c == '/' || c == '.') selected = (selected + 1) % Wallpaper::COUNT;
            else if (c == CardputerWifi::HELP_KEY) {
                static const char* const LINES[] = {"Left / Right : Choose", "Enter : OK", "Del : Go back"};
                Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
                for (bool open = true; open; delay(10)) {
                    const CardputerWifi::Keys more = CardputerWifi::readKeys();
                    if (more.del || more.esc) open = false;
                    for (char k : more.word) open = open && k != CardputerWifi::HELP_KEY;
                }
            } else {
                continue;
            }
            redraw = true;
        }
        delay(10);
    }
    Wallpaper::select(selected);
}

Node PLAYER[] = {
    online("Web Radio", radioIcon, ONLY(WebRadio, [] { Player::setFnVolume(true); if (ensureWifi()) runWebRadio(); })),
    app("Music Player", musicIcon, ONLY(MusicPlayer, runMusicPlayer)),
};
Node AUDIO_TOOLS[] = {
    app("Voice Memo", memoIcon, ONLY(VoiceMemo, runVoiceMemo)),
    app("Sound Meter", meterIcon, ONLY(SoundMeter, runSoundMeter)),
};
Node FUN[] = {
    app("Sound Box", soundboxIcon, ONLY(SoundBox, runSoundBox)),
    app("Moo Box", mooIcon, ONLY(MooBox, runMooBox)),
};
Node GUITAR[] = {
    app("Guitar Tuner", tunerIcon, ONLY(Tuner, runTuner)),
    app("Metronome", metronomeIcon, ONLY(Metronome, runMetronome)),
};
Node RELAXATION[] = {
    app("Relax", relaxIcon, ONLY(Relax, runRelax)),
    app("Car Travel", carIcon, ONLY(CarTravel, runCarTravel)),
    app("Fireworks", fireworksIcon, ONLY(Fireworks, runFireworks)),
};
Node AUDIO[] = {
    folder("Player", playerFolderIcon, PLAYER),
    folder("Tools", audioToolsFolderIcon, AUDIO_TOOLS),
    folder("Fun", funFolderIcon, FUN),
    folder("Guitar", guitarFolderIcon, GUITAR),
    folder("Relaxation", relaxFolderIcon, RELAXATION),
};
Node PC[] = {
    app("Keyboard", keyboardIcon, ONLY(Keyboard, runKeyboard)),
    app("Air Mouse", mouseIcon, ONLY(AirMouse, runAirMouse)),
    app("ShortCut", shortcutIcon, ONLY(ShortCut, runShortCut)),
    app("Vault", vaultIcon, ONLY(Vault, runVault)),
    app("Gamepad", gamepadIcon, ONLY(Gamepad, runGamepad)),
};
Node TOOLS[] = {
    app("Torch", torchIcon, ONLY(Torch, runTorch)),
    app("Spirit Level", levelIcon, ONLY(SpiritLevel, runSpiritLevel)),
    app("Calculator", calculatorIcon, ONLY(Calculator, runCalculator)),
    app("Converter", converterIcon, ONLY(Converter, runConverter)),
    app("QR Code", qrIcon, ONLY(QrCode, runQrCode)),
    app("TV Remote", remoteIcon, ONLY(Remote, runRemote)),
    app("Morse", morseIcon, ONLY(Morse, runMorse)),
    folder("PC", pcFolderIcon, PC),
};
Node ORGANIZER[] = {
    app("TaskList", taskListIcon, ONLY(TaskList, runTaskList)),
    app("Calendar", calendarIcon, ONLY(Calendar, runCalendar)),
    app("Days Left", daysIcon, ONLY(DaysLeft, runDaysLeft)),
    app("Notepad", notepadIcon, ONLY(Notepad, runNotepad)),
};
Node THINKING[] = {
    app("Mystery Word", mysteryIcon, ONLY(MysteryWord, runMysteryWord)),
    app("Hangman", hangmanIcon, ONLY(Hangman, runHangman)),
    app("Numbers & Letters", lettersIcon, ONLY(NumbersLetters, runNumbersLetters)),
    app("Minesweeper", mineIcon, ONLY(Minesweeper, runMinesweeper)),
    app("Echo", echoIcon, ONLY(Echo, runEcho)),
};
Node SKILL[] = {
    app("Marble Maze", mazeIcon, ONLY(MarbleMaze, runMarbleMaze)),
    app("Tightrope", ropeIcon, ONLY(Tightrope, runTightrope)),
    app("Brick Breaker", bricksIcon, ONLY(Bricks, runBricks)),
    app("Reflex Duel", duelIcon, ONLY(ReflexDuel, runReflexDuel)),
    app("Word Rain", rainIcon, ONLY(WordRain, runWordRain)),
    app("Vocalize", vocalizeIcon, ONLY(Vocalize, runVocalize)),
};
Node FRIENDS[] = {
    app("Dice", diceIcon, ONLY(Dice, runDice)),
    app("PassBomb", bombIcon, ONLY(PassBomb, runPassBomb)),
};
Node GAME[] = {
    folder("Brain", brainFolderIcon, THINKING),
    folder("Action", actionFolderIcon, SKILL),
    folder("Party", partyFolderIcon, FRIENDS),
};
Node CLOCK[] = {
    app("Alarm", alarmIcon, ONLY(Alarm, runAlarm)),
    app("Countdown", countdownIcon, ONLY(Countdown, runCountdown)),
    app("Stopwatch", stopwatchIcon, ONLY(Stopwatch, runStopwatch)),
    app("Pomodoro", pomodoroIcon, ONLY(Pomodoro, runPomodoro)),
    online("World Clock", globeIcon, ONLY(WorldClock, [] { if (ensureWifi()) runWorldClock(); })),
};
Node SETTINGS[] = {
    app("Language", languageIcon, chooseLanguage),
    app("Wallpaper", wallpaperIcon, ONLY(Wallpaper, chooseWallpaper)),
    app("Wi-Fi Setup", wifiIcon, runWifiSetup),
    online("Wi-Fi Transfer", transferIcon, ONLY(Transfer, [] { if (ensureWifi()) runTransfer(); })),
    app("USB Drive", usbIcon, ONLY(UsbDrive, runUsbDrive)),
    app("Charge", chargeIcon, ONLY(Charge, runCharge)),
};
Node SERVICE[] = {
    online("Weather", weatherIcon, ONLY(Weather, [] { if (ensureWifi()) runWeather(); })),
    app("News", newsIcon, ONLY(News, runNews)),
};
Node CAP_LORA[] = {
    app("GPS", gpsIcon, ONLY(Gps, runGps)),
    app("Speedometer", speedometerIcon, ONLY(Speedometer, runSpeedometer)),
    app("GPS Track", trackIcon, ONLY(GpsTrack, runGpsTrack)),
    app("Find Back", findIcon, ONLY(FindBack, runFindBack)),
    app("Geocaching", treasureIcon, ONLY(Geocaching, runGeocaching)),
    app("Zone Alert", zoneIcon, ONLY(ZoneAlert, runZoneAlert)),
    app("Sun Clock", sunIcon, ONLY(SunClock, runSunClock)),
    app("Radio Analyzer", analyzerIcon, ONLY(RadioAnalyzer, runRadioAnalyzer)),
};
Node BLE[] = {
    app("BLE Scanner", bleScanIcon, ONLY(BleScan, runBleScan)),
    app("BLE Radar", bleRadarIcon, ONLY(BleRadar, runBleRadar)),
};
Node MODULES[] = {
    folder("BLE", bleFolderIcon, BLE),
    folder("Cap LoRa", loraFolderIcon, CAP_LORA),
    app("MeshChat", meshChatIcon, ONLY(MeshChat, runMeshChat)),
};
Node TOP[] = {
    folder("Audio", audioFolderIcon, AUDIO),
    online("Assistant", assistantIcon, ONLY(Assistant, assistantHub)),
    folder("Tools", toolsFolderIcon, TOOLS),
    folder("Organizer", organizerFolderIcon, ORGANIZER),
    folder("Clock", clockFolderIcon, CLOCK),
    folder("Game", gameFolderIcon, GAME),
    folder("Modules", modulesFolderIcon, MODULES),
    folder("Internet", serviceFolderIcon, SERVICE),
    folder("System", settingsFolderIcon, SETTINGS),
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

// Le nom de l'appli qui porte cette fonction, pour le journal des plantages
const char* appName(const Node& node, void (*run)()) {
    if (node.run == run) return node.name;
    for (int i = 0; i < node.count; i++) {
        if (const char* found = appName(node.items[i], run)) return found;
    }
    return nullptr;
}

// Le bluetooth n'est garde que pour les applis qui s'en servent
void launch(void (*run)()) {
    CrashLog::entering(appName(ROOT, run));
    if (run != ONLY(Keyboard, runKeyboard) && run != ONLY(AirMouse, runAirMouse) && run != ONLY(Gamepad, runGamepad) && run != ONLY(ShortCut, runShortCut) && run != ONLY(Vault, runVault) && run != ONLY(BleScan, runBleScan) &&
        run != ONLY(BleRadar, runBleRadar))
        BleLink::release();
    // Les applis a son : Fn + fleches ou Fn + - / + y reglent le volume
    static void (*const SOUND_APPS[])() = {
        ONLY(News, runNews), ONLY(VoiceMemo, runVoiceMemo), ONLY(Dice, runDice), ONLY(PassBomb, runPassBomb), ONLY(MarbleMaze, runMarbleMaze), ONLY(Tightrope, runTightrope), ONLY(Bricks, runBricks), ONLY(Echo, runEcho),
        ONLY(Vocalize, runVocalize), ONLY(ReflexDuel, runReflexDuel), ONLY(WordRain, runWordRain), ONLY(Minesweeper, runMinesweeper), ONLY(Hangman, runHangman), ONLY(MysteryWord, runMysteryWord),
        ONLY(NumbersLetters, runNumbersLetters), ONLY(CarTravel, runCarTravel), ONLY(MusicPlayer, runMusicPlayer), ONLY(Relax, runRelax), ONLY(Metronome, runMetronome), ONLY(Fireworks, runFireworks),
        ONLY(SoundBox, runSoundBox), ONLY(MooBox, runMooBox), ONLY(BleScan, runBleScan), ONLY(BleRadar, runBleRadar), ONLY(ZoneAlert, runZoneAlert)};
    bool sound = run == ONLY(Assistant, assistantHub);
    for (auto app : SOUND_APPS) sound = sound || run == app;
    const bool before = Player::setFnVolume(sound);
    run();
    Player::setFnVolume(before);
    // Les applis clavier, souris et manette revenaient par un redemarrage : ecran a rallumer, et la touche de
    // sortie encore enfoncee ne doit pas agir dans le menu
    M5Cardputer.Display.setBrightness(Player::brightness * 255 / 100);
    while (M5Cardputer.Keyboard.isPressed()) {
        M5Cardputer.update();
        delay(10);
    }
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
        if (!found || found->run == ONLY(Assistant, assistantHub)) continue;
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

#if ZAB_CAPTURE
// Dossiers ouverts puis entree choisie, ex. "Tools / PC / Keyboard" (pilotage des captures, voir pilot.cpp)
String wherePath() {
    String text;
    for (int i = 1; i <= depth; i++) {
        if (i > 1) text += " / ";
        text += path[i]->name;
    }
    if (depth) text += " / ";
    text += chosen().name;
    return text;
}
#endif

bool localMode = false;  // lance sans WiFi : les applis "online" sont cachees

// Une connexion obtenue depuis (Wi-Fi Setup) met fin au mode local
bool offline() {
    if (localMode && WiFi.status() == WL_CONNECTED) localMode = false;
    return localMode;
}

bool shown(const Node& node) {
    if (node.items) {  // un dossier : s'il lui reste quelque chose
        for (int i = 0; i < node.count; i++) {
            if (shown(node.items[i])) return true;
        }
        return false;
    }
    if (!node.run) return false;  // appli non retenue a la compilation (appflags.h)
    if (node.run == ONLY(MeshChat, runMeshChat) && !meshChatInstalled()) return false;  // rien a lancer
    return !offline() || !node.wifi;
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

// La rubrique ou l'on est : en couleur "multicolore", elle donne la teinte, jusque dans ses applis
void followSection() {
    Player::setSection(int((depth ? path[1] : &chosen()) - TOP));
}

// "shift" decale les tuiles pendant le glissement
void drawTiles(lgfx::LGFXBase& g, int top, int shift) {
    const uint16_t accent = Player::color();
    Wallpaper::paint(g, BAND_Y, BAND_H, top);
    const std::vector<int> entries = listed();
    const int count = entries.size(), at = place(entries);
    for (int k = -2; k <= 2; k++) {
        const int x = 120 + k * PITCH + shift;
        if (x < -PITCH / 2 || x > 240 + PITCH / 2) continue;
        const int index = at + k;
        if (!count || (!loops(entries) && (index < 0 || index >= count))) continue;
        const Node& node = current().items[entries[(index % count + count) % count]];
        const bool centre = abs(x - 120) < PITCH / 2;
        // a la racine, chaque rubrique garde sa propre teinte
        const uint16_t tint = Player::multicolor() && !depth ? Player::sectionColor(int(&node - TOP)) : accent;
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
        Wallpaper::paint(lcd, NAME_Y, 135 - NAME_Y, top);
        lcd.setFont(&Fonts::bold9);
        lcd.setTextColor(BLACK);  // une ombre, pour se lire sur un fond
        lcd.drawCentreString(tr(chosen().name), 121, top + 1);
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
        Wallpaper::paint(lcd, NAME_Y, 135 - NAME_Y, top);
        lcd.setTextColor(WHITE);
        lcd.drawString(tr("Brightness"), 24, top + 2);
        lcd.drawRightString(String(Player::brightness) + " %", 216, top + 2);
        lcd.fillRect(100, top + 6, 76, 7, 0x3186);
        lcd.fillRect(100, top + 6, Player::brightness * 76 / 100, 7, Player::color());
    });
}

// Transparence des tuiles, de 0 (pleines) a 100 % (le fond seul), reglee avec [ et ]
int fade() {
    static int value = -1;
    if (value < 0) value = constrain(Config::getInt("iconfade", 0), 0, 100);
    return value;
}

int fadeWanted = -1;

int transparency() { return fadeWanted >= 0 ? fadeWanted : fade(); }

// Prend aussi la place du nom, un instant
void drawTransparencyLine() {
    CardputerWifi::buffered(0, NAME_Y, 240, 135 - NAME_Y, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int top = NAME_Y + CardputerWifi::dy();
        Wallpaper::paint(lcd, NAME_Y, 135 - NAME_Y, top);
        lcd.setTextColor(WHITE);
        lcd.drawString(tr("Transparency"), 24, top + 2);
        lcd.drawRightString(String(transparency()) + " %", 216, top + 2);
        lcd.fillRect(120, top + 6, 56, 7, 0x3186);
        lcd.fillRect(120, top + 6, transparency() * 56 / 100, 7, Player::color());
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
        "[ / ] : Icon transparency",
        "C : Change the color",
        "G0 : Screenshot",
        "Esc : First level",
    };
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return;
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY || Player::isEscape(c)) return;
            Player::scrollHelp(c);
        }
        delay(10);
    }
}

// Melange l'image des tuiles avec le fond seul, par tranches pour menager la memoire
void blendTiles(M5Canvas& tiles) {
    const int clear = (transparency() * 32 + 50) / 100;  // de 0 (tuile) a 32 (fond)
    if (!clear) return;
    constexpr int SLICE = 17;
    M5Canvas back(&M5Cardputer.Display);
    back.setColorDepth(16);
    if (!back.createSprite(240, SLICE)) return;
    uint16_t* front = static_cast<uint16_t*>(tiles.getBuffer());
    const uint16_t* behind = static_cast<const uint16_t*>(back.getBuffer());
    for (int top = 0; top < BAND_H; top += SLICE) {
        const int rows = min(SLICE, BAND_H - top);
        Wallpaper::paint(back, BAND_Y + top, rows, 0);
        for (int i = 0; i < 240 * rows; i++) {
            uint16_t& pixel = front[top * 240 + i];
            if (pixel == behind[i]) continue;
            // Octets inverses dans l'image. Les trois couleurs sont ecartees dans 32 bits (V en haut,
            // R et B en bas) : chacune a la place de grandir sans deborder sur sa voisine
            uint32_t a = __builtin_bswap16(pixel), b = __builtin_bswap16(behind[i]);
            a = (a | a << 16) & 0x07E0F81F;
            b = (b | b << 16) & 0x07E0F81F;
            const uint32_t mixed = ((a * (32 - clear) + b * clear) >> 5) & 0x07E0F81F;
            pixel = __builtin_bswap16(uint16_t(mixed | mixed >> 16));
        }
    }
    back.deleteSprite();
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
        blendTiles(canvas);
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

// Le titre, la batterie, le WiFi et les points de ce qui tourne en fond
void drawTopBar() {
    auto& screen = M5Cardputer.Display;
    screen.setFont(&Fonts::small);
    String title = depth ? "" : ROOT.name;
    for (int i = 1; i <= depth; i++) title += String(i > 1 ? " > " : "") + tr(path[i]->name);
    if (!depth && offline()) title += tr(" : local");
    // par morceaux composes hors ecran : peindre le fond a meme l'ecran se verrait
    CardputerWifi::buffered(0, 0, 240, BAND_Y, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        Wallpaper::paint(lcd, 0, BAND_Y, y);
        lcd.setTextColor(Player::color());
        lcd.drawString(title, 8, 2 + y);
        if (batteryLevel() >= 0) {  // la place permet ici le chiffre
            lcd.setTextColor(Wallpaper::current() ? LIGHTGREY : DARKGREY);
            lcd.drawRightString(String(batteryLevel()) + " %", 184, 2 + y);
        }
        drawWifiIcon();
        lcd.drawFastHLine(0, 20 + y, 240, 0x3186);
    });
    // ce qui tourne en fond : apres le titre, ou sous le trait s'il prend toute la place
    const int after = 8 + screen.textWidth(title) + 8;
    if (after <= 122) Background::drawDots(after, 10);
    else Background::drawDots(6, 27);
}

void drawMenu() {
    listed();  // le choix doit etre montre avant d'en prendre la couleur
    followSection();
    drawTopBar();
    constexpr int GAP = BAND_Y + BAND_H;
    CardputerWifi::buffered(0, GAP, 240, NAME_Y - GAP, [&]() {
        Wallpaper::paint(CardputerWifi::gfx(), GAP, NAME_Y - GAP, GAP + CardputerWifi::dy());
    });
    drawName();
    showTiles(0);
}

}  // namespace

String appArgs;

bool ensureWifi() {
    CardputerWifi::clearEscape();
    const bool card = CardputerWifi::beginSD();
    if (WiFi.status() == WL_CONNECTED) {
        // La veille du wifi hache les flux ; elle reste pourtant obligatoire si le Bluetooth est allume,
        // sinon l'ESP32 s'arrete net
        WiFi.setSleep(btStarted());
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
    WiFi.setSleep(btStarted());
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
    Background::keep();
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
    WiFi.setSleep(btStarted());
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
    // Cap LoRa : sa radio partage les fils de la carte SD ; non selectionnee, elle ne la gene pas
    if (M5.getBoard() == m5::board_t::board_M5CardputerADV) {
        pinMode(5, OUTPUT);
        digitalWrite(5, HIGH);
    }
    esp_register_shutdown_handler(keepSession);
    SerialLink::begin();
    Screenshot::begin();
    Background::begin();  // captures d'ecran, minuteries et reveil, dans toutes les applis
    CardputerWifi::setLandscape();
    CardputerWifi::setTranslator(tr);
    CardputerWifi::setUiFont(&Fonts::small);
    M5Cardputer.Display.setFont(&Fonts::small);
    if (CardputerWifi::beginSD()) {
        CrashLog::save();
        I18n::load();
        Player::loadColor();
        Player::loadBrightness();
        CardputerWifi::setPreferred(Config::getString("wifi", ""));
    }
    M5Cardputer.Display.setBrightness(Player::brightness * 255 / 100);
    Splash::show();
}

void loop() {
    static bool redraw = true;
    static bool first = true;
    if (first) {
        first = false;
        const bool back = esp_reset_reason() == ESP_RST_SW && comeBack == BACK_TO_ASSISTANT && restartedOnExit();
        comeBack = 0;
        const bool again = resumeSession();
        if (back && HAS_Assistant) launch(ONLY(Assistant, assistantHub));
        else if (!again) startWifi();
    }
    SerialLink::poll();  // le PC lit ou ecrit la carte SD
#if ZAB_CAPTURE
    const String asked = Pilot::wanted();
    if (asked.length()) {
        if (Node* found = findApp(ROOT, asked.c_str())) {
            launch(found->run);
            redraw = true;
        }
    }
    if (Pilot::whereRequested()) Pilot::answerWhere(wherePath());
#endif
    Reminders::tick();   // les alarmes du calendrier
    static uint32_t shownUntil = 0;  // fin d'affichage de la luminosite
    static uint8_t shownDots = 0;
    if (Background::dots() != shownDots) redraw = true;
    if (redraw) {
        shownDots = Background::dots();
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
        if (c == '[' || c == ']') {
            fadeWanted = constrain(transparency() + (c == ']' ? 10 : -10), 0, 100);
            Config::set("iconfade", fadeWanted);
            showTiles(0);
            drawTransparencyLine();
            shownUntil = millis() + 1200;
        }
        if (c == 'c' || c == 'C') {
            Player::stepColor();
            drawMenu();
            shownUntil = 0;
        }
        if (c == CardputerWifi::HELP_KEY) {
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
        followSection();
        if (Player::multicolor() && !depth) drawTopBar();  // le titre change de teinte avec la rubrique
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
        CrashLog::entering("");
        redraw = true;
    }
    delay(10);
}
