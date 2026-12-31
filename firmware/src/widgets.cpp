// Elements d'ecran communs a plusieurs applis.
#include "widgets.h"
#include "i18n.h"

#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>

#include "apps.h"
#include "player.h"

namespace Widgets {

using namespace Player;

// ---------------------------------------------------------------- chiffres

// Facon matrice de LED : des points carres, les eteints restant visibles
constexpr uint16_t UNLIT = 0x2104;
constexpr int CELL = 5, DOT = 4;  // pas de la grille et cote d'un point
constexpr int ROWS = 9, DIGIT_COLS = 6, SIGN_COLS = 2;
static_assert(DIGITS_H == ROWS * CELL, "hauteur des chiffres");

// Une ligne par octet, colonne de gauche dans le bit de poids fort
const uint8_t DIGITS[10][ROWS] = {
    {0x1E, 0x3F, 0x33, 0x33, 0x33, 0x33, 0x33, 0x3F, 0x1E},
    {0x0C, 0x1C, 0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3F, 0x3F},
    {0x3E, 0x3F, 0x03, 0x03, 0x1F, 0x3E, 0x30, 0x3F, 0x3F},
    {0x3E, 0x3F, 0x03, 0x03, 0x1F, 0x03, 0x03, 0x3F, 0x3E},
    {0x33, 0x33, 0x33, 0x33, 0x3F, 0x3F, 0x03, 0x03, 0x03},
    {0x3F, 0x3F, 0x30, 0x30, 0x3E, 0x3F, 0x03, 0x3F, 0x3E},
    {0x1F, 0x3F, 0x30, 0x30, 0x3E, 0x3F, 0x33, 0x3F, 0x1E},
    {0x3F, 0x3F, 0x03, 0x03, 0x06, 0x0C, 0x0C, 0x0C, 0x0C},
    {0x1E, 0x3F, 0x33, 0x33, 0x1E, 0x33, 0x33, 0x3F, 0x1E},
    {0x1E, 0x3F, 0x33, 0x3F, 0x1F, 0x03, 0x03, 0x3F, 0x3E},
};
const uint8_t COLON[ROWS] = {0, 0, 3, 3, 0, 3, 3, 0, 0};
const uint8_t PERIOD[ROWS] = {0, 0, 0, 0, 0, 0, 0, 3, 3};

bool isSign(char c) { return c == ':' || c == '.'; }

String hms(uint32_t seconds) {
    char text[9];
    snprintf(text, sizeof(text), "%02u:%02u:%02u", unsigned(seconds / 3600 % 100),
             unsigned(seconds / 60 % 60), unsigned(seconds % 60));
    return text;
}

// Chiffres, ":" et ".", sur une zone de "area" lignes a partir de "top".
// "cursor" souligne un chiffre (-1 : aucun) ; "lit" faux eteint tout
void drawTime(int top, int area, const String& time, int cursor, bool lit) {
    const char* text = time.c_str();
    CardputerWifi::buffered(0, top, 240, area, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = top + CardputerWifi::dy();
        const uint16_t ink = lit ? color() : UNLIT;
        // Une colonne vide entre deux signes
        int cols = -1;
        for (const char* c = text; *c; c++) cols += (isSign(*c) ? SIGN_COLS : DIGIT_COLS) + 1;
        const int left = (240 - cols * CELL) / 2;

        lcd.startWrite();
        lcd.fillRect(0, y, 240, area, BLACK);
        for (int x = left % CELL; x + DOT <= 240; x += CELL) {
            for (int row = 0; row < ROWS; row++) lcd.fillRect(x, y + row * CELL, DOT, DOT, UNLIT);
        }
        int x = left, digits = 0;
        for (const char* c = text; *c; c++) {
            const int width = isSign(*c) ? SIGN_COLS : DIGIT_COLS;
            const uint8_t* glyph = *c == ':' ? COLON : *c == '.' ? PERIOD : DIGITS[*c - '0'];
            for (int row = 0; row < ROWS; row++) {
                for (int col = 0; col < width; col++) {
                    if (glyph[row] & 1 << (width - 1 - col)) {
                        lcd.fillRect(x + col * CELL, y + row * CELL, DOT, DOT, ink);
                    }
                }
            }
            if (!isSign(*c) && digits++ == cursor) {
                lcd.fillRect(x, y + DIGITS_H + 2, width * CELL - 1, 3, WHITE);
            }
            x += (width + 1) * CELL;
        }
        lcd.endWrite();
    });
}

void drawSmallDigits(lgfx::LovyanGFX& g, int x, int y, const String& digits, int cell, uint16_t ink) {
    for (char c : digits) {
        for (int row = 0; row < ROWS; row++) {
            for (int col = 0; col < DIGIT_COLS; col++) {
                const bool lit = isdigit((unsigned char)c) && DIGITS[c - '0'][row] & 1 << (DIGIT_COLS - 1 - col);
                g.fillRect(x + col * cell, y + row * cell, cell - 1, cell - 1, lit ? ink : UNLIT);
            }
        }
        x += (DIGIT_COLS + 1) * cell;
    }
}

void drawHeader(const char* title, const String& right) {
    CardputerWifi::buffered(0, 0, 240, 21, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, y, 240, 21, BLACK);
        lcd.setTextColor(color());
        lcd.drawString(tr(title), 8, 2 + y);
        lcd.setTextColor(DARKGREY);
        lcd.drawRightString(tr(right.c_str()), 184, 2 + y);
        drawWifiIcon();
        lcd.drawFastHLine(0, 20 + y, 240, DIM);
    });
}

void drawFooter(const String& left) {
    CardputerWifi::buffered(0, 118, 240, 17, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 118 + y, 240, 17, BLACK);
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr(left.c_str()), 8, 119 + y);
    });
}

void openApp() {
    CardputerWifi::beginSD();
    loadColor();
    setupAudio();
    applySettings();
    M5Cardputer.Display.fillScreen(BLACK);
}

}  // namespace Widgets
