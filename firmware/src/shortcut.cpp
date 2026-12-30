// Raccourcis pour le PC : une touche du Cardputer, une action.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <WiFi.h>

#include "apps.h"
#include "config.h"
#include "hidlink.h"
#include "player.h"
#include "usbport.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr uint8_t CTRL = 0x01, SHIFT_MOD = 0x02, ALT = 0x04, WIN = 0x08;

struct Shortcut {
    char key;             // touche du Cardputer
    const char* cap;      // ce qu'on affiche pour elle
    const char* label;
    uint16_t media;       // touche multimedia, sinon 0
    uint8_t mods, usage;  // raccourci clavier
};

const Shortcut SHORTCUTS[] = {
    {' ', "Spc", N_("Play"), 0x00CD, 0, 0},
    {';', ";", "Vol +", 0x00E9, 0, 0},
    {'.', ".", "Vol -", 0x00EA, 0, 0},
    {',', ",", N_("Prev"), 0x00B6, 0, 0},
    {'/', "/", N_("Next"), 0x00B5, 0, 0},
    {'m', "M", N_("Mute"), 0x00E2, 0, 0},
    {'k', "K", N_("Mic"), 0, WIN | ALT, 0x0E},
    {'t', "T", N_("Teams"), 0, CTRL | SHIFT_MOD, 0x10},  // Ctrl+Shift+M
    {'l', "L", N_("Lock"), 0, WIN, 0x0F},
    {'d', "D", N_("Desktop"), 0, WIN, 0x07},
    {'s', "S", N_("Capture"), 0, WIN | SHIFT_MOD, 0x16},
    {'[', "[", N_("Slide <"), 0, 0, 0x4B},  // page precedente
    {']', "]", N_("Slide >"), 0, 0, 0x4E},
};
constexpr int COUNT = sizeof(SHORTCUTS) / sizeof(SHORTCUTS[0]);
constexpr int NEXT_SLIDE = COUNT - 1;

// Trois colonnes ; la derniere tuile occupe la cinquieme ligne
void drawTile(int i, bool pressed) {
    auto& lcd = M5Cardputer.Display;
    const int x = 2 + (i % 3) * 79, y = 22 + (i / 3) * 19;
    const uint16_t paper = pressed ? color() : BLACK;
    lcd.fillRect(x, y, 78, 18, paper);
    lcd.drawRoundRect(x, y, 78, 18, 3, pressed ? color() : DIM);
    lcd.setTextColor(pressed ? BLACK : color());
    lcd.drawString(SHORTCUTS[i].cap, x + 4, y + 1);
    lcd.setTextColor(pressed ? BLACK : WHITE);
    lcd.drawRightString(tr(SHORTCUTS[i].label), x + 74, y + 1);
}

void drawStatus(bool connected, bool ble) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(0, 119, 160, 16, BLACK);
    lcd.setTextColor(connected ? color() : DARKGREY);
    char text[64];
        snprintf(text, sizeof(text), "%s", tr("Plug the USB cable"));
    if (ble) BleLink::report(text, sizeof(text));
    if (ble && BleLink::unpaired(text)) snprintf(text, sizeof(text), "%s", tr("Pair \"ZAB Input\""));
    lcd.drawString(connected ? tr("Connected") : text, 4, 119);
}

void drawScreen(bool connected, bool ble) {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader("SHORTCUT", ble ? "Bluetooth" : "USB");
    for (int i = 0; i < COUNT; i++) drawTile(i, false);
    drawStatus(connected, ble);
    M5Cardputer.Display.setTextColor(DARKGREY);
    M5Cardputer.Display.drawRightString(tr("H : Help"), 236, 119);
}

void send(const Shortcut& shortcut, bool ble) {
    if (shortcut.media) {
        ble ? BleLink::media(shortcut.media) : UsbLink::media(shortcut.media);
        return;
    }
    uint8_t keys[6] = {shortcut.usage}, none[6] = {0};
    // En AZERTY, le M n'est pas a la meme place
    if (shortcut.key == 't' && Config::getString("kbdLayout", "FR") != "US") keys[0] = 0x33;
    ble ? BleLink::send(shortcut.mods, keys) : UsbLink::send(shortcut.mods, keys);
    delay(30);
    ble ? BleLink::send(0, none) : UsbLink::send(0, none);
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Spc : Play / Pause",
        "; . : Volume up / down",
        ", / : Previous / Next track",
        "M : Mute the sound",
        "K : Microphone (Win+Alt+K)",
        "T : Teams microphone",
        "L : Lock the PC",
        "D : Show the desktop",
        "S : Screen capture",
        "[ / ] : Previous / Next slide",
        "Enter : Next slide",
        "C : Change the color",
        "P : Forget pairings",
        "Opt : Dark screen",
        "Del : Close this help",
        "Esc : Quit (restart)",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi(bool ble) {
    auto connected = [&]() { return ble ? BleLink::connected() : UsbLink::connected(); };
    bool help = false, linked = connected();
    uint32_t seen = 0, flashedAt = 0;
    int flashed = -1;
    drawScreen(linked, ble);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        int fire = !help && keys.enter ? NEXT_SLIDE : -1;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            const char low = c >= 'A' && c <= 'Z' ? c + 32 : c;
            if (low == 'h') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
            } else if (low == 'c') {
                stepColor();
                drawScreen(linked, ble);
            } else if (low == 'p') {
                if (ble) BleLink::forget();
            } else {
                for (int i = 0; i < COUNT; i++) {
                    if (SHORTCUTS[i].key == low) fire = i;
                }
            }
        }
        if (closeHelp) {
            help = false;
            flashed = -1;
            drawScreen(linked, ble);
        }
        if (fire >= 0 && linked && !help) {
            if (flashed >= 0) drawTile(flashed, false);
            flashed = fire;
            drawTile(flashed, true);
            flashedAt = millis();
            send(SHORTCUTS[fire], ble);
        }
        if (flashed >= 0 && !help && millis() - flashedAt > 200) {
            drawTile(flashed, false);
            flashed = -1;
        }
        const bool news = ble && BleLink::changes() != seen;
        if (connected() != linked || news) {
            linked = connected();
            if (ble) seen = BleLink::changes();
            if (!help) drawStatus(linked, ble);
        }
        delay(8);
    }
}

}  // namespace

void runShortCut() {
    openApp();
    CardputerWifi::beginSD();
    const std::vector<String> links = {"USB", "Bluetooth"};
    const int choice = CardputerWifi::selectFromList("ShortCut", links, 0);
    if (choice < 0) return;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    const bool ble = choice == 1;
    if (ble && !BleLink::available()) {
        CardputerWifi::showAndWait("Restart for Bluetooth", "Then open ShortCut first");
        ESP.restart();
    }
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setFont(&Fonts::small);
    if (ble) BleLink::begin("ZAB Input");
    else UsbLink::beginShortcuts();
    loopUi(ble);
    restartFromUsb();  // ni l'USB ni le Bluetooth ne s'arretent proprement
}
