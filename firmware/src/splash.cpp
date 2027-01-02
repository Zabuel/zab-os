#include "splash.h"

#include <M5Cardputer.h>
#include <CardputerWifiUI.h>

#include "i18n.h"

namespace Splash {
namespace {

constexpr uint32_t SHOWN_MS = 3000;
constexpr int HORIZON = 96;

constexpr uint16_t rgb(int r, int g, int b) { return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3); }
constexpr uint16_t NIGHT = rgb(10, 0, 25), GRID = rgb(0, 190, 220), SUN = rgb(255, 170, 40),
                   SHADOW = rgb(40, 0, 70);

// Le ciel, du violet profond au rose
uint16_t sky(int y) {
    const float t = y / float(HORIZON - 1);
    return rgb(15 + int(175 * t), int(30 * t), 45 + int(75 * t));
}

// Des lettres en pixels : une ligne par rangee, '#' allume
struct Glyph {
    const char* letter;
    const char* rows[8];
};

const Glyph TITLE[] = {
    {"Z", {"#####", "#####", "...##", "..##.", ".##..", "##...", "#####", "#####"}},
    {"A", {".###.", "#####", "##.##", "##.##", "#####", "#####", "##.##", "##.##"}},
    {"B", {"####.", "##.##", "##.##", "####.", "##.##", "##.##", "#####", "####."}},
    {"-", {"...", "...", "...", "###", "###", "...", "...", "..."}},
    {"O", {".###.", "#####", "##.##", "##.##", "##.##", "##.##", "#####", ".###."}},
    {"S", {".####", "#####", "##...", "####.", ".####", "...##", "#####", "####."}},
};

const Glyph SMALL[] = {
    {"A", {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {"H", {"#..#", "#..#", "#..#", "####", "#..#", "#..#", "#..#"}},
    {"F", {"####", "#...", "#...", "###.", "#...", "#...", "#..."}},
    {"a", {"....", "....", ".##.", "...#", ".###", "#..#", ".###"}},
    {"d", {"...#", "...#", ".###", "#..#", "#..#", "#..#", ".###"}},
    {"e", {"....", "....", ".##.", "#..#", "####", "#...", ".###"}},
    {"f", {"..##", ".#..", "###.", ".#..", ".#..", ".#..", ".#.."}},
    {"i", {".#.", "...", "##.", ".#.", ".#.", ".#.", "###"}},
    {"l", {"#.", "#.", "#.", "#.", "#.", "#.", ".#"}},
    {"n", {"....", "....", "###.", "#..#", "#..#", "#..#", "#..#"}},
    {"p", {"....", "....", "###.", "#..#", "###.", "#...", "#..."}},
    {"u", {"....", "....", "#..#", "#..#", "#..#", "#..#", ".###"}},
    {"y", {"....", "....", "#..#", "#..#", ".###", "...#", ".##."}},
    {" ", {"..", "..", "..", "..", "..", "..", ".."}},
    {":", {".", ".", "#", ".", "#", ".", "."}},
    {"+", {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {"ヘ", {".....", ".....", "..#..", ".#.#.", "#...#", "....#", "....."}},
    {"ル", {".#.#.", ".#.#.", ".#.#.", ".#.#.", ".#.##", "#..#.", "#.#.."}},
    {"プ", {"....###", "#####.#", "....###", "....#..", "...#...", "..#....", ".#....."}},
};

template <size_t N>
const Glyph* find(const Glyph (&font)[N], const char* text) {
    for (const Glyph& g : font) {
        if (!strncmp(text, g.letter, strlen(g.letter))) return &g;
    }
    return nullptr;
}

// Largeur en points de pixel art, une colonne vide entre deux lettres
template <size_t N>
int width(const Glyph (&font)[N], const char* text) {
    int w = -1;
    while (const Glyph* g = *text ? find(font, text) : nullptr) {
        w += strlen(g->rows[0]) + 1;
        text += strlen(g->letter);
    }
    return w;
}

// "ink(rangee)" donne la couleur de chaque rangee ; "size" : cote d'un point
template <size_t N, class Ink>
void write(lgfx::LovyanGFX& lcd, const Glyph (&font)[N], const char* text, int x, int y, int rows, int size, Ink ink) {
    while (const Glyph* g = *text ? find(font, text) : nullptr) {
        const int cols = strlen(g->rows[0]);
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (g->rows[r][c] == '#') lcd.fillRect(x + c * size, y + r * size, size, size, ink(r));
            }
        }
        x += (cols + 1) * size;
        text += strlen(g->letter);
    }
}

void draw() {
    auto& lcd = CardputerWifi::gfx();
    const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
    for (int y = 0; y < HORIZON; y++) lcd.drawFastHLine(ox, y + oy, 240, sky(y));
    uint32_t seed = 7;  // les memes etoiles a chaque bande
    for (int i = 0; i < 40; i++) {
        seed = seed * 1103515245 + 12345;
        lcd.drawPixel((seed >> 8) % 240 + ox, (seed >> 20) % 50 + oy, WHITE);
    }
    // Le soleil et ses stries
    lcd.fillCircle(120 + ox, HORIZON + oy, 32, SUN);
    const int stripes[] = {74, 81, 87, 92};
    for (int k = 0; k < 4; k++) lcd.fillRect(86 + ox, stripes[k] + oy, 69, 1 + k / 2, sky(stripes[k]));
    // Le sol et sa grille en perspective
    lcd.fillRect(ox, HORIZON + oy, 240, 135 - HORIZON, NIGHT);
    for (int y : {97, 101, 107, 116, 129}) lcd.drawFastHLine(ox, y + oy, 240, GRID);
    for (int x = -240; x <= 480; x += 40) lcd.drawLine(120 + (x - 120) / 6 + ox, HORIZON + oy, x + ox, 134 + oy, GRID);

    const int left = (240 - width(TITLE, "ZAB-OS") * 5) / 2;
    write(lcd, TITLE, "ZAB-OS", left + 3 + ox, 17 + oy, 8, 5, [](int) { return SHADOW; });
    write(lcd, TITLE, "ZAB-OS", left + ox, 14 + oy, 8, 5, [](int r) {
        static const uint16_t BANDS[] = {rgb(255, 255, 255), rgb(255, 225, 90), rgb(255, 120, 60), rgb(255, 50, 130)};
        return BANDS[r / 2];
    });

    // Comment obtenir l'aide, en bas a droite
    const char* help = tr("Help : Fn+Aa");  // les lettres de chaque traduction sont dans SMALL
    const int w = width(SMALL, help) * 2, x = 235 - w;
    lcd.fillRect(x - 4 + ox, 114 + oy, w + 8, 19, NIGHT);
    write(lcd, SMALL, help, x + ox, 117 + oy, 7, 2, [](int) { return uint16_t(WHITE); });
}

bool pressed() {
    M5Cardputer.update();
    return M5Cardputer.Keyboard.isPressed();
}

}  // namespace

void show() {
    CardputerWifi::bufferedScreen(draw);
    const uint32_t from = millis();
    while (millis() - from < SHOWN_MS && !pressed()) delay(10);
    while (pressed()) delay(10);  // la touche qui passe l'ecran ne doit pas etre tapee ensuite
}

}  // namespace Splash
