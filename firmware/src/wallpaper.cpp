// Les fonds restent sombres : les tuiles et le texte blanc doivent ressortir
#include "wallpaper.h"

#include <math.h>

#include "config.h"
#include "i18n.h"

namespace Wallpaper {
namespace {

int chosen = -1;  // pas encore lu

uint16_t rgb(int r, int g, int b) { return uint16_t((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3); }

struct Painter {
    lgfx::LGFXBase& g;
    int dy;  // decalage de l'ecran vers l'image

    void rect(int x, int y, int w, int h, uint16_t c) { g.fillRect(x, y + dy, w, h, c); }
    void disc(int x, int y, int r, uint16_t c) { g.fillCircle(x, y + dy, r, c); }
    void tri(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
        g.fillTriangle(x0, y0 + dy, x1, y1 + dy, x2, y2 + dy, c);
    }
    void line(int x0, int y0, int x1, int y1, uint16_t c) { g.drawLine(x0, y0 + dy, x1, y1 + dy, c); }
    // degrade vertical de la ligne "from" a la ligne "to", par bandes de 3
    void fade(int from, int to, int r0, int g0, int b0, int r1, int g1, int b1) {
        for (int y = from; y < to; y += 3) {
            const int k = y - from, n = to - from;
            rect(0, y, 240, min(3, to - y), rgb(r0 + (r1 - r0) * k / n, g0 + (g1 - g0) * k / n, b0 + (b1 - b0) * k / n));
        }
    }
    void stars(int count, int below, uint32_t seed) {  // toujours aux memes places
        for (int i = 0; i < count; i++) {
            seed = seed * 1103515245 + 12345;
            const int x = (seed >> 8) % 240;
            seed = seed * 1103515245 + 12345;
            const int y = (seed >> 8) % below;
            const int size = i % 9 ? 1 : 2;
            rect(x, y, size, size, i % 3 ? rgb(120, 130, 170) : rgb(230, 230, 255));
        }
    }
};

void night(Painter& p) {
    p.fade(0, 135, 2, 4, 20, 20, 30, 74);
    p.stars(70, 118, 7);
    p.disc(160, 27, 6, rgb(230, 226, 180));
    p.disc(157, 25, 5, rgb(4, 8, 27));
    p.tri(-20, 135, 50, 108, 130, 135, rgb(4, 8, 18));
    p.tri(70, 135, 170, 112, 260, 135, rgb(6, 12, 26));
}

void sunset(Painter& p) {
    p.fade(0, 111, 30, 8, 60, 150, 50, 30);
    p.disc(120, 111, 42, rgb(230, 150, 30));
    for (int i = 0; i < 4; i++) p.rect(78, 84 + i * 7, 84, 1 + i / 2, rgb(115 + i * 10, 36 + i * 4, 40));
    p.fade(111, 135, 40, 12, 44, 8, 4, 16);
    for (int i = 0; i < 6; i++) p.rect(120 - 36 + i * 5, 114 + i * 4, 72 - i * 10, 1, rgb(150, 80, 30));
}

void mountains(Painter& p) {
    p.fade(0, 135, 10, 34, 70, 50, 96, 130);
    p.tri(-10, 122, 80, 23, 170, 122, rgb(34, 50, 82));
    p.tri(66, 38, 80, 23, 94, 38, rgb(190, 200, 215));
    p.tri(70, 122, 160, 28, 250, 122, rgb(24, 40, 66));
    p.tri(146, 43, 160, 28, 174, 43, rgb(200, 210, 222));
    p.rect(0, 121, 240, 14, rgb(12, 36, 28));
}

void neon(Painter& p) {
    p.fade(0, 78, 6, 0, 22, 44, 0, 62);
    p.stars(30, 60, 21);
    p.rect(0, 78, 240, 57, rgb(10, 0, 24));
    const uint16_t grid = rgb(150, 20, 150);
    for (int i = -8; i <= 8; i++) p.line(120 + i * 6, 78, 120 + i * 44, 135, grid);
    for (int y = 78, step = 3; y < 135; y += step, step += 2) p.rect(0, y, 240, 1, grid);
    p.rect(0, 77, 240, 2, rgb(40, 200, 220));
}

void ocean(Painter& p) {
    p.fade(0, 60, 8, 20, 48, 40, 70, 110);
    p.rect(0, 60, 240, 75, rgb(4, 40, 72));
    for (int band = 0; band < 5; band++) {
        const int base = 68 + band * 15;
        const uint16_t c = rgb(4 + band * 2, 52 - band * 6, 92 - band * 9);
        for (int x = -12 + band * 7 % 24; x < 260; x += 24) p.disc(x, base + 8, 14, c);
        p.rect(0, base + 8, 240, 8, c);
        for (int x = -12 + band * 7 % 24; x < 260; x += 48) p.rect(x - 5, base - 5, 10, 1, rgb(90, 150, 180));
    }
}

void forest(Painter& p) {
    p.fade(0, 135, 6, 22, 30, 34, 70, 50);
    p.disc(80, 27, 6, rgb(170, 190, 150));
    for (int layer = 0; layer < 2; layer++) {
        const uint16_t c = layer ? rgb(2, 24, 16) : rgb(12, 44, 32);
        const int foot = layer ? 135 : 122, tall = layer ? 40 : 52, gap = layer ? 26 : 34;
        for (int x = layer * 13; x < 260; x += gap) {
            const int h = tall - (x * 7) % 17;
            p.tri(x - 13, foot, x, foot - h, x + 13, foot, c);
            p.tri(x - 10, foot - h / 3, x, foot - h - 6, x + 10, foot - h / 3, c);
        }
    }
}

void city(Painter& p) {
    p.fade(0, 135, 14, 8, 40, 70, 34, 80);
    p.stars(25, 60, 3);
    for (int x = 0, i = 0; x < 240; i++) {
        const int w = 18 + (i * 7) % 15, h = 30 + (i * 37) % 55;
        p.rect(x, 135 - h, w - 2, h, i % 2 ? rgb(8, 8, 22) : rgb(18, 14, 36));
        for (int wy = 135 - h + 5; wy < 130; wy += 9) {
            for (int wx = x + 3; wx + 3 < x + w - 2; wx += 7) {
                if ((wx * 13 + wy * 7) % 5 < 2) p.rect(wx, wy, 3, 4, rgb(220, 180, 70));
            }
        }
        x += w;
    }
}

// Manga : des traits de vitesse vers le centre, une trame de points et des petales
void manga(Painter& p) {
    p.fade(0, 135, 34, 10, 54, 90, 20, 80);
    for (int i = 0; i < 44; i++) {
        const float a = i * 6.2831853f / 44 + (i % 3) * 0.04f;
        const float reach = 62 + (i * 29) % 34;
        const int x = 120 + int(cosf(a) * 170), y = 68 + int(sinf(a) * 110);
        const int tx = 120 + int(cosf(a) * reach * 1.3f), ty = 68 + int(sinf(a) * reach * 0.6f);
        const int wx = int(-sinf(a) * (2 + i % 4)), wy = int(cosf(a) * (2 + i % 4));
        p.tri(x + wx, y + wy, x - wx, y - wy, tx, ty, i % 4 ? rgb(230, 225, 240) : rgb(255, 120, 180));
    }
    p.rect(0, 0, 240, 20, rgb(34, 10, 54));  // le titre du menu reste lisible
    for (int y = 100; y < 135; y += 6) {
        for (int x = (y / 6 % 2) * 3; x < 66 - (135 - y); x += 6) p.disc(x, y, 1, rgb(255, 150, 200));
    }
    static const int PETALS[][2] = {{80, 26}, {160, 30}, {78, 70}, {162, 92}, {200, 118}, {228, 106}};
    for (const auto& at : PETALS) {
        p.disc(at[0], at[1], 3, rgb(255, 170, 200));
        p.disc(at[0] + 3, at[1] + 2, 2, rgb(255, 200, 220));
    }
}

// Course : le damier, la piste en perspective et deux bolides
void race(Painter& p) {
    p.fade(0, 66, 16, 40, 90, 120, 150, 190);
    for (int x = 0; x < 240; x += 6) {
        for (int y = 21; y < 33; y += 6) p.rect(x, y, 6, 6, (x / 6 + y / 6) % 2 ? rgb(230, 230, 230) : rgb(20, 20, 20));
    }
    p.rect(0, 66, 240, 69, rgb(20, 90, 36));
    p.tri(108, 66, -20, 135, 260, 135, rgb(52, 52, 60));
    p.tri(108, 66, 132, 66, 260, 135, rgb(52, 52, 60));
    for (int y = 70, step = 4; y < 135; y += step, step += 2) {
        const int half = 12 + (y - 66) * 128 / 69;
        const uint16_t kerb = step % 4 ? rgb(230, 230, 230) : rgb(200, 30, 30);
        p.rect(120 - half - 6, y, 6, step, kerb);
        p.rect(120 + half, y, 6, step, kerb);
        p.rect(119, y, 3, step / 2, rgb(240, 220, 90));
    }
    for (int side = 0; side < 2; side++) {
        const int x = side ? 198 : 8;
        const uint16_t body = side ? rgb(30, 110, 230) : rgb(220, 30, 30);
        p.rect(x + 2, 108, 30, 4, body);        // aileron
        p.rect(x + 12, 112, 10, 8, body);       // habitacle
        p.rect(x + 13, 113, 8, 4, rgb(150, 220, 255));
        p.rect(x + 6, 119, 22, 11, body);       // caisse
        p.rect(x, 118, 7, 14, rgb(8, 8, 8));    // roues
        p.rect(x + 27, 118, 7, 14, rgb(8, 8, 8));
        p.rect(x + 15, 119, 4, 11, rgb(240, 240, 240));
    }
}

// Heavy metal : des eclairs, des flammes et des clous
void metal(Painter& p) {
    p.fade(0, 135, 6, 4, 8, 70, 4, 4);
    for (int side = 0; side < 2; side++) {
        const int x = side ? 160 : 80;
        const uint16_t c = rgb(200, 220, 255);
        p.tri(x + 4, 21, x - 5, 58, x + 2, 52, c);
        p.tri(x + 5, 46, x - 1, 54, x - 3, 96, c);
    }
    for (int layer = 0; layer < 3; layer++) {
        const uint16_t c = layer == 0 ? rgb(170, 20, 10) : layer == 1 ? rgb(240, 100, 10) : rgb(255, 200, 40);
        for (int x = layer * 7; x < 260; x += 22) {
            const int h = 42 - layer * 12 - (x * 13) % 11;
            p.tri(x - 14, 135, x + (x % 3 - 1) * 7, 135 - h, x + 14, 135, c);
        }
    }
    for (int x = 5; x < 240; x += 16) p.tri(x - 5, 21, x + 5, 21, x, 30, rgb(150, 150, 165));
}

}  // namespace

const char* name(int index) {
    static const char* const NAMES[COUNT] = {N_("None"),      N_("Night"), N_("Sunset"), N_("Mountains"),
                                             N_("Neon grid"), N_("Ocean"), N_("Forest"), N_("City"),
                                             N_("Manga"),     N_("Race"),  N_("Heavy metal")};
    return NAMES[index];
}

int current() {
    if (chosen < 0) chosen = abs(Config::getInt("wallpaper", 0)) % COUNT;
    return chosen;
}

void select(int index) {
    chosen = index;
    Config::set("wallpaper", index);
}

void paint(lgfx::LGFXBase& g, int top, int height, int at, int index) {
    g.setClipRect(0, at, 240, height);
    Painter p{g, at - top};
    static void (*const PAINT[COUNT])(Painter&) = {nullptr, night,  sunset, mountains, neon, ocean,
                                                  forest,  city,   manga,  race,      metal};
    if (PAINT[index]) PAINT[index](p);
    else g.fillRect(0, at, 240, height, BLACK);
    g.clearClipRect();
}

}  // namespace Wallpaper
