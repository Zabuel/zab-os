// Niveau a bulle, avec le capteur de mouvement du Cardputer ADV.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifiUI.h>
#include <math.h>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr int CX = 66, CY = 70, RADIUS = 46, BUBBLE = 10;
constexpr float RANGE = 15.0f;  // degres qui menent la bulle au bord
constexpr float LEVEL = 0.5f;   // en dessous, c'est "de niveau"

void drawBubble(float x, float y) {
    const bool flat = fabsf(x) < LEVEL && fabsf(y) < LEVEL;
    CardputerWifi::buffered(0, 22, 240, 95, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int o = CardputerWifi::dy();
        lcd.fillRect(0, 22 + o, 240, 95, BLACK);
        lcd.drawCircle(CX, CY + o, RADIUS, DARKGREY);
        lcd.drawCircle(CX, CY + o, BUBBLE + 3, flat ? GREEN : DARKGREY);
        lcd.drawFastHLine(CX - RADIUS, CY + o, 2 * RADIUS, DIM);
        lcd.drawFastVLine(CX, CY - RADIUS + o, 2 * RADIUS, DIM);
        // La bulle monte du cote le plus haut, sans sortir du cercle
        float px = x / RANGE, py = -y / RANGE;
        const float length = sqrtf(px * px + py * py);
        if (length > 1) {
            px /= length;
            py /= length;
        }
        const int reach = RADIUS - BUBBLE - 1;
        lcd.fillCircle(CX + lroundf(px * reach), CY + o + lroundf(py * reach), BUBBLE,
                       flat ? GREEN : color());

        const float values[] = {x, y};
        for (int i = 0; i < 2; i++) {
            const int top = 30 + i * 32 + o;
            lcd.setTextColor(DARKGREY);
            lcd.drawString(i ? "Y :" : "X :", 126, top + 8);
            lcd.setFont(&Fonts::bold12);
            lcd.setTextColor(WHITE);
            lcd.drawRightString(String(values[i], 1), 230, top + 4);
            lcd.setFont(&Fonts::small);
        }
        lcd.setTextColor(flat ? GREEN : DARKGREY);
        lcd.drawString(tr(flat ? N_("LEVEL") : N_("degrees")), 126, 96 + o);
    });
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Lay the Cardputer flat",
        "Bubble goes to the high side",
        "Enter : Set this as level",
        "R : Reset the calibration",
        "Del : Return to the level",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

}  // namespace

void runSpiritLevel() {
    openApp();
    if (!M5.Imu.isEnabled()) {
        CardputerWifi::showAndWait("Spirit Level", "No motion sensor found");
        return;
    }
    // Calage enregistre, en centiemes de degre
    float zeroX = Config::getInt("levelX", 0) / 100.0f;
    float zeroY = Config::getInt("levelY", 0) / 100.0f;
    float rawX = 0, rawY = 0;
    bool help = false, redraw = true, first = true;
    uint32_t drawn = 0;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == 'h' || c == 'H') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
            } else if (c == 'r' || c == 'R') {
                zeroX = zeroY = 0;
                Config::set("levelX", 0);
                Config::set("levelY", 0);
            }
        }
        if (!help && keys.enter) {
            zeroX = rawX;
            zeroY = rawY;
            Config::set("levelX", int(lroundf(zeroX * 100)));
            Config::set("levelY", int(lroundf(zeroY * 100)));
        }
        if (closeHelp) {
            help = false;
            redraw = true;
            M5Cardputer.Display.fillScreen(BLACK);
        }

        M5.Imu.update();
        float ax, ay, az;
        if (M5.Imu.getAccel(&ax, &ay, &az)) {
            const float x = atan2f(ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
            const float y = atan2f(ay, sqrtf(ax * ax + az * az)) * RAD_TO_DEG;
            // Lissage : la bulle ne tremble pas
            const float weight = first ? 1.0f : 0.08f;
            rawX += (x - rawX) * weight;
            rawY += (y - rawY) * weight;
            first = false;
        }
        if (!help && (redraw || millis() - drawn > 40)) {
            if (redraw) {
                drawHeader("SPIRIT LEVEL", "");
                drawFooter("Enter : Set zero");
                redraw = false;
            }
            drawn = millis();
            drawBubble(rawX - zeroX, rawY - zeroY);
        }
        delay(5);
    }
}
