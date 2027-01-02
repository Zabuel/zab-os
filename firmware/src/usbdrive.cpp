// Lecteur USB : la carte SD vue comme une cle par le PC. Pendant ce mode le
// firmware ne touche plus aux fichiers : le PC lit et ecrit les secteurs.
#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <USBMSC.h>

#include "hidlink.h"
#include <WiFi.h>

#include "apps.h"
#include "i18n.h"
#include "player.h"
#include "config.h"
#include "widgets.h"
#include "screenshot.h"

namespace {

using namespace Widgets;

constexpr uint32_t QUIET_MS = 3000;  // sans ecriture avant de pouvoir sortir

volatile uint32_t lastRead = 0, lastWrite = 0;
volatile bool ejected = false;

// Ces trois fonctions sont appelees par la tache USB
int32_t onRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t size) {
    const uint32_t sector = SD.sectorSize();
    if (offset || !sector || size % sector) return -1;
    for (uint32_t i = 0; i < size / sector; i++) {
        if (!SD.readRAW(static_cast<uint8_t*>(buffer) + i * sector, lba + i)) return -1;
    }
    lastRead = millis();
    return size;
}

int32_t onWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t size) {
    const uint32_t sector = SD.sectorSize();
    if (offset || !sector || size % sector) return -1;
    lastWrite = millis();
    for (uint32_t i = 0; i < size / sector; i++) {
        if (!SD.writeRAW(buffer + i * sector, lba + i)) return -1;
    }
    lastWrite = millis();
    return size;
}

bool onStartStop(uint8_t, bool start, bool loadEject) {
    if (loadEject) ejected = !start;
    return true;
}

// Debranche la carte du PC, la remonte et relit les reglages qu'il a pu changer
void leave(USBMSC& drive) {
    drive.mediaPresent(false);
    delay(500);
    UsbLink::park();
    SD.end();
    if (CardputerWifi::beginSD()) {
        I18n::load();
        Player::loadColor();
        Player::loadBrightness();
        CardputerWifi::setPreferred(Config::getString("wifi", ""));
    }
    M5Cardputer.Display.setBrightness(Player::brightness * 255 / 100);
    Screenshot::enable(true);
    CardputerWifi::clearEscape();
}

void drawStatus(const String& text, uint16_t tint) {
    CardputerWifi::buffered(0, 78, 240, 17, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int top = 78 + CardputerWifi::dy();
        lcd.fillRect(0, top, 240, 17, BLACK);
        lcd.setTextColor(tint);
        lcd.drawCentreString(text, 120, top);
    });
}

void drawScreen() {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    drawHeader("USB DRIVE", String(uint32_t(SD.cardSize() / (1024 * 1024 * 1024.0) + 0.5)) + " GB");
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr("Plug the USB cable into the PC"), 120, 36);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr("Eject the drive on the PC first"), 120, 100);
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "The PC sees the SD card",     "Eject it on the PC, then",
        "Esc : Menu", "No exit while the PC writes",
        "Del : Close this help",
    };
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

}  // namespace

void runUsbDrive() {
    openApp();
    if (!CardputerWifi::beginSD() || !SD.numSectors()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
#if ZAB_CAPTURE
    // Capture d'ecran (tools/capture_apps.py) : le SHOT reste autorise, et UsbLink::begin() (hidusb.cpp)
    // est deja un no-op dans cette version, donc rien ici ne reconfigure vraiment l'USB ni ne coupe la
    // liaison serie du pilotage. Le firmware ordinaire, lui, coupe bien les captures (le PC ecrit la carte)
#else
    Screenshot::enable(false);  // le PC ecrit sur la carte
#endif
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);

    USBMSC& drive = UsbLink::disk();
    lastRead = lastWrite = 0;
    ejected = false;
    drive.vendorID("ZAB");
    drive.productID("Cardputer SD");
    drive.productRevision("1.0");
    drive.onRead(onRead);
    drive.onWrite(onWrite);
    drive.onStartStop(onStartStop);
    drive.mediaPresent(true);
    drive.begin(SD.numSectors(), SD.sectorSize());
    UsbLink::begin();
    drawScreen();

    String shown;
    bool help = false;
    uint32_t refused = 0;  // fin du message "attends"
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const uint32_t now = millis();
        const bool writing = lastWrite && now - lastWrite < QUIET_MS;
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (help) Player::scrollHelp(c);
            if (c == CardputerWifi::HELP_KEY) {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            }
            if (!Player::isEscape(c)) continue;
            if (writing) refused = now + 2000;
            else {
                leave(drive);
                return;
            }
        }
        if (closeHelp) {
            help = false;
            drawScreen();
            shown = "";
        }
        const bool reading = lastRead && now - lastRead < 500;
        const String status = tr(now < refused ? N_("Wait, the PC is writing")
                              : ejected     ? N_("Ejected : you can leave")
                              : writing     ? N_("Writing...")
                              : reading     ? N_("Reading...")
                                            : N_("Ready"));
        if (!help && status != shown) {
            shown = status;
            drawStatus(status, writing || now < refused ? RED : Player::color());
        }
        delay(20);
    }
}
