// Torche : l'ecran blanc a la luminosite maximale ; la luminosite d'avant revient en sortant.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>

#include "apps.h"
#include "player.h"
#include "widgets.h"

void runTorch() {
    Widgets::openApp();
    auto& lcd = M5Cardputer.Display;
    const uint8_t before = lcd.getBrightness();
    lcd.fillScreen(WHITE);
    lcd.setBrightness(255);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool leave = keys.del || keys.esc;
        for (char c : keys.word) leave = leave || Player::isEscape(c);
        if (leave) break;
        delay(10);
    }
    lcd.fillScreen(BLACK);
    lcd.setBrightness(before);
}
