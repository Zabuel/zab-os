#include "game.h"
#include "i18n.h"
#include "fonts_latin.h"

#include <math.h>

#include "config.h"
#include "player.h"

namespace Game {

Canvas::Canvas() : M5Canvas(&M5Cardputer.Display) {
    setColorDepth(4);
    ok = createSprite(240, 135) != nullptr;
    if (!ok) return;
    const uint16_t inks[] = {BLACK, Player::color(), WHITE, 0x52AA, RED, GREEN, 0x365D, YELLOW, 0xFDD2, 0xAB67, 0x3B7B};
    for (size_t i = 0; i < sizeof(inks) / sizeof(inks[0]); i++) setPaletteColor(i, inks[i]);
    setFont(&Fonts::small);
}

bool leaving(const CardputerWifi::Keys& keys) {
    if (keys.del) return true;
    for (char c : keys.word) {
        if (Player::isEscape(c)) return true;
    }
    return false;
}

bool intro(const char* title, const char* const* lines, int count, const char* extra, char* pressed) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(Player::color());
    lcd.drawString(tr(title), 6, 2);
    lcd.drawFastHLine(0, 20, 240, 0x3186);
    lcd.setTextColor(WHITE);
    for (int i = 0; i < count; i++) lcd.drawString(tr(lines[i]), 6, 25 + i * 17);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr("Enter : Start    Del : Back"), 120, 119);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys)) return false;
        if (keys.enter) return true;
        for (char c : keys.word) {
            if (extra && strchr(extra, c)) {
                *pressed = c;
                return true;
            }
        }
        delay(10);
    }
}

bool again(const String& title, const String& line, const String& second) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setFont(&Fonts::bold12);
    lcd.setTextColor(Player::color());
    lcd.drawCentreString(tr(title.c_str()), 120, 22);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr(line.c_str()), 120, 62);
    lcd.drawCentreString(tr(second.c_str()), 120, 82);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr("Enter : Again    Del : Back"), 120, 119);
    if (!wait(600)) return false;  // le temps de lacher les touches
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys)) return false;
        if (keys.enter) return true;
        delay(10);
    }
}

int best(const char* key, int score) {
    const int kept = Config::getInt(key, 0);
    if (score <= kept) return kept;
    Config::set(key, score);
    return score;
}

bool slope(float& x, float& y) {
    float ax, ay, az;
    M5.Imu.update();
    if (!M5.Imu.getAccel(&ax, &ay, &az)) return false;
    x = -atan2f(ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
    y = atan2f(ay, sqrtf(ax * ax + az * az)) * RAD_TO_DEG;
    return true;
}

void beep(int frequency, int ms) { M5Cardputer.Speaker.tone(frequency, ms); }

void thick(Canvas& g, int x0, int y0, int x1, int y1, int radius, uint8_t ink) {
    const float dx = x1 - x0, dy = y1 - y0, length = sqrtf(dx * dx + dy * dy);
    if (length < 1) return;
    const int nx = lroundf(-dy / length * radius), ny = lroundf(dx / length * radius);
    g.fillTriangle(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, ink);
    g.fillTriangle(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, ink);
}

void noMemory(const char* title) { CardputerWifi::showAndWait(title, "Not enough memory"); }

bool wait(uint32_t ms) {
    const uint32_t start = millis();
    while (millis() - start < ms) {
        if (leaving(CardputerWifi::readKeys())) return false;
        delay(10);
    }
    return true;
}

}  // namespace Game
