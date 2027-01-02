#include "game.h"
#include "i18n.h"
#include "fonts_latin.h"

#include <math.h>
#include <memory>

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

namespace {

struct {
    const char* title;
    const char* const* lines;
    int count;
} rules;

void drawRules(const char* title, const char* const* lines, int count) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(Player::color());
    lcd.drawString(tr(title), 6, 2);
    lcd.drawFastHLine(0, 20, 240, 0x3186);
    lcd.setTextColor(WHITE);
    const int total = count + (Player::fnVolumeOn() ? 1 : 0);  // plus la ligne du volume
    const int pitch = total > 6 ? 16 : total > 5 ? 18 : 20;
    const int top = 21 + (114 - pitch * total) / 2 + 2;  // au milieu de la place
    for (int i = 0; i < count; i++) lcd.drawString(tr(lines[i]), 6, top + i * pitch);
    if (total > count) lcd.drawString(tr("Fn + Up / Down, - / + : Volume"), 6, top + count * pitch);
    lcd.setTextColor(DARKGREY);
}

}  // namespace

bool help(const CardputerWifi::Keys& keys) {
    bool asked = false;
    for (char c : keys.word) asked = asked || c == CardputerWifi::HELP_KEY;
    if (!asked || !rules.lines) return false;
    drawRules(rules.title, rules.lines, rules.count);
    for (;;) {
        const CardputerWifi::Keys next = CardputerWifi::readKeys();
        if (next.enter || next.del || !next.word.empty()) return true;
        delay(10);
    }
}

bool intro(const char* title, const char* const* lines, int count, const char* extra, char* pressed) {
    auto& lcd = M5Cardputer.Display;
    rules = {title, lines, count};
    drawRules(title, lines, count);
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
    lcd.drawCentreString(tr(title.c_str()), 120, 32);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr(line.c_str()), 120, 76);
    lcd.drawCentreString(tr(second.c_str()), 120, 100);
    lcd.setTextColor(DARKGREY);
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

void bang(Canvas& g) {
    constexpr int COUNT = 8800, RATE = 11025;
    std::unique_ptr<int16_t[]> noise(new (std::nothrow) int16_t[COUNT]);
    if (noise) {
        float low = 0;
        for (int i = 0; i < COUNT; i++) {
            low += 0.25f * (int(esp_random() % 60000) - 30000 - low);
            const float fade = 1.0f - float(i) / COUNT;
            noise[i] = int16_t(constrain(low * 2.2f * fade * fade, -32000.0f, 32000.0f));
        }
        M5Cardputer.Speaker.playRaw(noise.get(), COUNT, RATE, false, 1, 1, true);
    } else {
        beep(110, 800);  // memoire trop juste : au moins un son
    }
    for (int frame = 0; frame < 18; frame++) {
        g.fillScreen(frame % 2 ? BAD : SUN);
        for (int i = 0; i < 24; i++) {
            const float a = i * TWO_PI / 24;
            const int r = 20 + frame * 6 + esp_random() % 30;
            g.fillTriangle(120, 67, 120 + r * cosf(a - .08f), 67 + r * sinf(a - .08f), 120 + r * cosf(a + .08f),
                           67 + r * sinf(a + .08f), i % 2 ? LIGHT : THEME);
        }
        g.show();
        delay(60);
    }
    while (M5Cardputer.Speaker.isPlaying()) delay(5);
}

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
