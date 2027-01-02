#include "pixelart.h"

#include "fonts_latin.h"
#include "i18n.h"

namespace Pix {
namespace {

// Police 5 x 7 : une rangee par octet, le bit 4 a gauche
struct Glyph {
    char letter;
    uint8_t rows[7];
};

const Glyph FONT[] = {
    {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 30, 17, 17, 17, 30}}, {'C', {15, 16, 16, 16, 16, 16, 15}},
    {'D', {30, 17, 17, 17, 17, 17, 30}}, {'E', {31, 16, 30, 16, 16, 16, 31}}, {'F', {31, 16, 30, 16, 16, 16, 16}},
    {'G', {15, 16, 16, 23, 17, 17, 15}}, {'H', {17, 17, 31, 17, 17, 17, 17}}, {'I', {31, 4, 4, 4, 4, 4, 31}},
    {'J', {7, 2, 2, 2, 2, 18, 12}},      {'K', {17, 18, 28, 18, 17, 17, 17}}, {'L', {16, 16, 16, 16, 16, 16, 31}},
    {'M', {17, 27, 21, 21, 17, 17, 17}}, {'N', {17, 25, 21, 19, 17, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}},
    {'P', {30, 17, 17, 30, 16, 16, 16}}, {'Q', {14, 17, 17, 17, 21, 18, 13}}, {'R', {30, 17, 17, 30, 20, 18, 17}},
    {'S', {15, 16, 16, 14, 1, 1, 30}},   {'T', {31, 4, 4, 4, 4, 4, 4}},       {'U', {17, 17, 17, 17, 17, 17, 14}},
    {'V', {17, 17, 17, 17, 17, 10, 4}},  {'W', {17, 17, 17, 21, 21, 27, 17}}, {'X', {17, 10, 4, 4, 4, 10, 17}},
    {'Y', {17, 10, 4, 4, 4, 4, 4}},      {'Z', {31, 1, 2, 4, 8, 16, 31}},     {'0', {14, 17, 19, 21, 25, 17, 14}},
    {'1', {4, 12, 4, 4, 4, 4, 14}},      {'2', {14, 17, 1, 6, 8, 16, 31}},    {'3', {30, 1, 1, 14, 1, 1, 30}},
    {'4', {2, 6, 10, 18, 31, 2, 2}},     {'5', {31, 16, 30, 1, 1, 17, 14}},   {'6', {14, 16, 30, 17, 17, 17, 14}},
    {'7', {31, 1, 2, 4, 8, 8, 8}},       {'8', {14, 17, 14, 17, 17, 17, 14}}, {'9', {14, 17, 17, 15, 1, 1, 14}},
    {'+', {0, 4, 4, 31, 4, 4, 0}},       {'-', {0, 0, 0, 31, 0, 0, 0}},       {'x', {0, 17, 10, 4, 10, 17, 0}},
    {'=', {0, 0, 31, 0, 31, 0, 0}},      {'/', {1, 1, 2, 4, 8, 16, 16}},      {'_', {0, 0, 0, 0, 0, 0, 31}},
    {'?', {14, 17, 1, 6, 4, 0, 4}},      {'!', {4, 4, 4, 4, 4, 0, 4}},        {':', {0, 4, 0, 0, 0, 4, 0}},
    {'&', {12, 18, 12, 9, 21, 18, 13}},  {'|', {4, 0, 4, 4, 4, 4, 4}},
};

// Les points d'un accent, autour de la lettre : colonne (0 a 4), rangee (-2 et -1 au-dessus, 7 et 8 dessous)
struct Mark {
    int8_t count, dots[3][2];
};

const Mark NONE = {0, {}}, ACUTE = {2, {{3, -2}, {2, -1}}}, GRAVE = {2, {{1, -2}, {2, -1}}},
           HAT = {3, {{2, -2}, {1, -1}, {3, -1}}}, TREMA = {2, {{1, -2}, {3, -2}}},
           TILDE = {3, {{1, -1}, {2, -2}, {3, -1}}}, CEDILLA = {2, {{2, 7}, {1, 8}}};

// La lettre suivante d'un texte UTF-8 : sa forme de base et son accent ; avance "s"
char next(const char*& s, Mark& mark) {
    mark = NONE;
    const uint8_t first = *s++;
    if (first < 0x80) return first;
    const uint8_t second = *s ? *s++ : 0;
    if (first == 0xC2 && second == 0xA1) return '|';  // le point d'exclamation a l'envers
    if (first != 0xC3) return ' ';
    switch (second & ~0x20) {  // majuscule ou minuscule : meme dessin
        case 0x80: mark = GRAVE; return 'A';
        case 0x81: mark = ACUTE; return 'A';
        case 0x82: mark = HAT; return 'A';
        case 0x84: mark = TREMA; return 'A';
        case 0x87: mark = CEDILLA; return 'C';
        case 0x88: mark = GRAVE; return 'E';
        case 0x89: mark = ACUTE; return 'E';
        case 0x8A: mark = HAT; return 'E';
        case 0x8B: mark = TREMA; return 'E';
        case 0x8D: mark = ACUTE; return 'I';
        case 0x8E: mark = HAT; return 'I';
        case 0x8F: mark = TREMA; return 'I';
        case 0x91: mark = TILDE; return 'N';
        case 0x93: mark = ACUTE; return 'O';
        case 0x94: mark = HAT; return 'O';
        case 0x96: mark = TREMA; return 'O';
        case 0x99: mark = GRAVE; return 'U';
        case 0x9A: mark = ACUTE; return 'U';
        case 0x9B: mark = HAT; return 'U';
        case 0x9C: mark = TREMA; return 'U';
        default: return ' ';
    }
}

void draw(lgfx::LovyanGFX& g, const char* s, int x, int y, int k, uint16_t ink) {
    for (; *s; x += 6 * k) {
        Mark mark;
        const char letter = next(s, mark);
        for (const Glyph& glyph : FONT) {
            if (glyph.letter != letter) continue;
            for (int r = 0; r < 7; r++) {
                for (int c = 0; c < 5; c++) {
                    if (glyph.rows[r] & (16 >> c)) g.fillRect(x + c * k, y + r * k, k, k, ink);
                }
            }
            break;
        }
        for (int i = 0; i < mark.count; i++) g.fillRect(x + mark.dots[i][0] * k, y + mark.dots[i][1] * k, k, k, ink);
    }
}

}  // namespace

int width(const char* s, int k) {
    int count = 0;
    for (; *s; s++) count += (*s & 0xC0) != 0x80;  // les octets de suite d'un caractere UTF-8 ne comptent pas
    return count * 6 * k - k;
}

void text(lgfx::LovyanGFX& g, const char* s, int x, int y, int k, uint16_t ink, int32_t shadow) {
    if (shadow >= 0) draw(g, s, x + max(1, k / 2), y + max(1, k / 2), k, uint16_t(shadow));
    draw(g, s, x, y, k, ink);
}

void mid(lgfx::LovyanGFX& g, const char* s, int cx, int y, int k, uint16_t ink, int32_t shadow) {
    text(g, s, cx - width(s, k) / 2, y, k, ink, shadow);
}

void label(lgfx::LovyanGFX& g, const char* english, int cx, int y, int k, uint16_t ink, int32_t shadow) {
    if (I18n::lang() == I18n::JA) {
        g.setFont(&Fonts::small);
        if (shadow >= 0) {
            g.setTextColor(uint16_t(shadow));
            g.drawCentreString(tr(english), cx + 1, y + 1);
        }
        g.setTextColor(ink);
        g.drawCentreString(tr(english), cx, y);
        return;
    }
    String shown = tr(english);  // les accents sont dessines par la police en pixels
    shown.toUpperCase();
    mid(g, shown.c_str(), cx, y, k, ink, shadow);
}

void bevel(lgfx::LovyanGFX& g, int x, int y, int w, int h, uint16_t face, uint16_t light, uint16_t dark, int t) {
    g.fillRect(x, y, w, h, dark);
    g.fillRect(x, y, w - 1, h - 1, light);
    g.fillRect(x + t, y + t, w - 2 * t, h - 2 * t, face);
    g.fillRect(x + t, y + h - t, w - t, t, dark);
    g.fillRect(x + w - t, y + t, t, h - t, dark);
}

void sprite(lgfx::LovyanGFX& g, int x, int y, const char* const* rows, int count, const Dye* dyes, int dyeCount,
            int k) {
    for (int r = 0; r < count; r++) {
        for (int c = 0; rows[r][c]; c++) {
            for (int d = 0; d < dyeCount; d++) {
                if (dyes[d].letter == rows[r][c]) g.fillRect(x + c * k, y + r * k, k, k, dyes[d].color);
            }
        }
    }
}

}  // namespace Pix
