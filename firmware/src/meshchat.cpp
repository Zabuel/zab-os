// Modules > MeshChat : un raccourci vers le programme installe dans une autre partition (pose la
// par M5Launcher). zab-os le designe comme programme a demarrer puis redemarre ; il ne le modifie pas.
#include <CardputerWifiUI.h>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>

#include "apps.h"
#include "fonts_latin.h"
#include "i18n.h"
#include "player.h"

namespace {

// La premiere partition d'application, autre que celle de zab-os, qui contient un programme.
// M5Launcher n'en fait pas partie : sa partition n'est pas une "OTA".
const esp_partition_t* findOther() {
    const esp_partition_t* mine = esp_ota_get_running_partition();
    const esp_partition_t* found = nullptr;
    auto it = esp_partition_find(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, nullptr);
    for (; it; it = esp_partition_next(it)) {
        const esp_partition_t* part = esp_partition_get(it);
        esp_app_desc_t about;
        if (part->subtype < ESP_PARTITION_SUBTYPE_APP_OTA_MIN || part->subtype >= ESP_PARTITION_SUBTYPE_APP_OTA_MAX) continue;
        if (part->address == mine->address || !strncmp(part->label, "zabos", 5)) continue;
        if (esp_ota_get_partition_description(part, &about) != ESP_OK) continue;  // vide
        found = part;
        break;
    }
    esp_partition_iterator_release(it);
    return found;
}

// La table des partitions ne change pas pendant que zab-os tourne : cherchee une seule fois
const esp_partition_t* other() {
    static const esp_partition_t* const found = findOther();
    return found;
}

void drawQuestion() {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(Player::color());
        lcd.drawString("MESHCHAT", 8 + x, 2 + y);
        lcd.drawFastHLine(0, 20 + y, 240, 0x3186);
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(tr("Restart on MeshChat ?"), 120 + x, 37 + y);
        lcd.setTextColor(Player::color());
        lcd.drawCentreString(tr("To come back to zab-os :"), 120 + x, 70 + y);
        lcd.setTextColor(LIGHTGREY);
        lcd.drawCentreString(tr("switch off, then on,"), 120 + x, 89 + y);
        lcd.drawCentreString(tr("pick zab-os in M5Launcher"), 120 + x, 106 + y);
    });
}

const char* const HELP_LINES[] = {"Enter : Start MeshChat",      "Del : Back",
                                  "Needs a program installed",  "with M5Launcher",
                                  "in another partition",       "zab-os is not changed"};

}  // namespace

bool meshChatInstalled() { return other() != nullptr; }

void runMeshChat() {
    if (!other()) {  // demande a la voix sans rien d'installe
        CardputerWifi::showAndWait("MeshChat", "Not installed");
        return;
    }
    bool help = false;
    drawQuestion();
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return;
        bool close = keys.del;
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (help) close = true;
                else {
                    help = true;
                    Player::drawHelp(HELP_LINES, sizeof(HELP_LINES) / sizeof(HELP_LINES[0]), 0, false);
                }
            } else if (help) {
                Player::scrollHelp(c);
            }
        }
        if (close) {
            if (!help) return;
            help = false;
            drawQuestion();
        }
        if (keys.enter && !help) {
            // Verifie le programme avant de le designer : abime, on reste dans zab-os
            if (esp_ota_set_boot_partition(other()) != ESP_OK) {
                CardputerWifi::showAndWait("MeshChat", "Cannot start it");
                return;
            }
            ESP.restart();
        }
        delay(10);
    }
}
