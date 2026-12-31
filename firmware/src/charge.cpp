// Recharge : tout ce qui consomme est coupe ou ralenti, et une grande pile montre
// le niveau. La charge elle-meme est faite par le materiel (interrupteur sur ON).
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <WiFi.h>

#include "apps.h"
#include "i18n.h"
#include "player.h"

namespace {

using namespace Player;

constexpr int SEGMENTS = 5;
constexpr uint32_t SCREEN_OFF = 30000;

// -1 si la mesure n'est pas disponible
void drawBattery(int level) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        lcd.setTextColor(color());
        lcd.drawString(tr("Charge"), 8, 2);
        lcd.drawFastHLine(0, 20, 240, DIM);

        lcd.drawRoundRect(38, 30, 156, 58, 8, WHITE);
        lcd.drawRoundRect(39, 31, 154, 56, 7, WHITE);
        lcd.fillRoundRect(195, 47, 9, 24, 3, WHITE);
        // Un cran par tranche de 20 %, le premier reste tant qu'il y a du courant
        const int full = level < 0 ? 0 : constrain((level + 10) / 20, 1, SEGMENTS);
        const uint16_t ink = level <= 15 ? RED : color();
        for (int i = 0; i < full; i++) lcd.fillRoundRect(44 + i * 29, 36, 27, 46, 3, ink);

        lcd.setTextColor(WHITE);
        lcd.drawCentreString(level < 0 ? String("-- %") : String(level) + " %", 120, 94);
        lcd.setTextColor(DARKGREY);
        lcd.drawCentreString(tr("Plug USB, power switch ON"), 120, 114);
    });
}

int drawHelpScreen(int first) {
    static const char* const LINES[] = {
        tr("Plug USB, power switch ON"),
        "Screen turns off after 30 s",
        "Any key : Screen on",
        "Del : Back",
        "Esc : Return to menu",
    };
    return drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), first);
}

}  // namespace

void runCharge() {
    if (CardputerWifi::beginSD()) setupAudio();  // lit aussi la couleur enregistree
    loadBrightness();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    const uint32_t speed = getCpuFrequencyMhz();
    setCpuFrequencyMhz(80);
    const uint8_t normal = brightness * 255 / 100;
    M5Cardputer.Display.setBrightness(min<int>(normal, 60));

    float average = M5Cardputer.Power.getBatteryLevel();  // la mesure tremble
    int shown = int(average + 0.5f);
    drawBattery(shown);

    uint32_t readAt = millis(), used = millis();
    bool help = false, dozed = false;
    int helpLine = 0;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (dozed && !CardputerWifi::screenAsleep()) {  // une touche l'a rallume
            dozed = false;
            used = millis();
        }
        if (keys.del) {
            if (!help) break;
            help = false;
            drawBattery(shown);
        }
        bool leave = false;
        for (char c : keys.word) {
            used = millis();
            if (isEscape(c)) {
                leave = true;
            } else if (c == CardputerWifi::HELP_KEY) {
                help = !help;
                if (help) helpLine = drawHelpScreen(0);
                else drawBattery(shown);
            } else if (help && c == ';') {
                helpLine = drawHelpScreen(helpLine - 1);
            } else if (help && c == '.') {
                helpLine = drawHelpScreen(helpLine + 1);
            }
        }
        if (leave) break;
        if (millis() - readAt > 2000) {
            readAt = millis();
            average += (M5Cardputer.Power.getBatteryLevel() - average) * 0.2f;
            const int level = int(average + 0.5f);
            if (level != shown) {
                shown = level;
                if (!help) drawBattery(shown);
            }
        }
        if (!dozed && millis() - used > SCREEN_OFF) {
            dozed = true;
            CardputerWifi::sleepScreen();
        }
        delay(dozed ? 50 : 15);
    }
    CardputerWifi::wakeScreen();
    setCpuFrequencyMhz(speed);
    M5Cardputer.Display.setBrightness(normal);
}
