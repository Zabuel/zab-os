// Game > Reflex Duel : deux joueurs, une touche chacun, le premier apres "GO !" gagne la manche.
// Cinq scenes en plein ecran, dessinees et sonorisees par le calcul : rien a copier sur la carte.
#include <math.h>
#include <memory>

#include <CardputerWifiUI.h>
#include <M5Cardputer.h>

#include "apps.h"
#include "fonts_latin.h"
#include "game.h"
#include "i18n.h"
#include "pixelfont.h"
#include "player.h"
#include "widgets.h"

using namespace Game;

namespace {

enum Scene { WESTERN, SLAP, SAMURAI, PIE, CAKE, SCENES };
const char* const NAMES[] = {N_("Western"), N_("The slap"), N_("Samurai"), N_("Cream pie"), N_("The last cake"),
                             N_("Random")};

// Cinq couleurs libres de la palette, propres a chaque scene (les onze autres sont celles des jeux)
enum : uint8_t { A = 11, B, C, D, E };
const uint32_t PALETTES[SCENES][5] = {
    {0x3C3278, 0x553219, 0x000000, 0x000000, 0x000000},  // A ciel du soir
    {0x6E3C78, 0xA06EAA, 0xD7966E, 0x32231E, 0xF0786E},  // mur, reflets, ombre de peau, cheveux bruns, joue
    {0x23143C, 0xF0EBC8, 0x2D502D, 0xFA8CAA, 0x28783C},  // nuit, lune, herbe, petales, bambou
    {0xBEE1EB, 0x5AA050, 0x000000, 0x000000, 0x000000},  // ciel, pre
    {0x502828, 0xF0A0B4, 0x000000, 0x000000, 0x000000},  // salle, gateau
};

// ---------------------------------------------------------------- outils de dessin

void box(Canvas& g, int x0, int y0, int x1, int y1, uint8_t ink) { g.fillRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1, ink); }

// Un personnage en gros pixels (12 de large) ; "flip" le retourne, "lying" le couche sur le dos
void sprite(Canvas& g, const char* const* rows, int count, int x, int y, uint8_t shirt, bool flip, bool lying = false) {
    constexpr int SIZE = 4, WIDE = 12;
    for (int r = 0; r < count; r++) {
        for (int c = 0; c < WIDE; c++) {
            const char dot = rows[r][c];
            if (dot == '.') continue;
            const uint8_t ink = dot == 't' ? shirt : dot == 's' ? SKIN : dot == 'o' ? WOOD : dot == 'p' ? JEANS
                                : dot == 'y' ? SUN : dot == 'g' ? GREY : BACK;
            const int col = flip ? WIDE - 1 - c : c;
            if (lying) g.fillRect(x + (flip ? r : count - 1 - r) * SIZE, y + c * SIZE, SIZE, SIZE, ink);
            else g.fillRect(x + col * SIZE, y + r * SIZE, SIZE, SIZE, ink);
        }
    }
}

const char* const COWBOY[] = {
    "...oooo.....", "...oooo.....", ".oooooooo...", "...ssss.....", "...sksk.....", "...ssss.....", "..tttttt....",
    ".stttttts...", ".s.tttt.sgg.", ".s.tttt..g..", "...yyyy.....", "...pppp.....", "...p..p.....", "...p..p.....",
    "...p..p.....", "..oo..oo....",
};
const char* const GUY[] = {
    "...oooo.....", "...ssss.....", "...sksk.....", "...ssss.....", "..tttttt....", ".stttttts...", ".s.tttt.s...",
    ".s.tttt.....", "...yyyy.....", "...pppp.....", "...p..p.....", "...p..p.....", "...p..p.....", "..oo..oo....",
};
const char* const SWORDSMAN[] = {
    "....kk......", "...kkkk.....", "...ssss.....", "...sksk.....", "...ssss.....", "..tttttt....", ".sttttttt...",
    ".s.tttt.ss..", ".s.kkkk.....", "...tttt.....", "...tttt.....", "..tt..tt....", "..tt..tt....", "..oo..oo....",
};

// Une gerbe de points qui part de (x, y) vers "way" puis retombe ; le meme dessin a chaque image "t"
void burst(Canvas& g, int x, int y, int way, int t, uint8_t ink, int count, int size = 3) {
    for (int i = 0; i < count; i++) {
        const uint32_t h = (i + 1) * 2654435761u;  // un tirage fixe par point
        const float vx = 0.3f + (h >> 24) / 70.0f, vy = -4.0f + ((h >> 12) & 255) / 60.0f;
        const int px = x + int(way * vx * t), py = y + int(vy * t + 0.17f * t * t);
        if (py < 135) g.fillRect(px, py, size, size, ink);
    }
}

void star(Canvas& g, int x, int y, int r, uint8_t ink) {
    g.fillRect(x - r, y - 1, 2 * r + 1, 3, ink);
    g.fillRect(x - 1, y - r, 3, 2 * r + 1, ink);
}

// Un eclat a pointes inegales, plein
void splash(Canvas& g, int cx, int cy, float rx, float ry, uint8_t ink) {
    constexpr int POINTS = 22;  // une pointe sur deux
    int x0 = 0, y0 = 0;
    for (int i = 0; i <= POINTS; i++) {
        const int k = i % POINTS;
        const float a = TWO_PI * k / POINTS - PI / 2;
        const float r = k % 2 ? 0.74f : 1.0f + ((k * 7) % 5) * 0.06f;  // longueurs variees, toujours les memes
        const int x = cx + int(rx * r * cosf(a)), y = cy + int(ry * r * sinf(a));
        if (i) g.fillTriangle(cx, cy, x0, y0, x, y, ink);
        x0 = x;
        y0 = y;
    }
}

// Les couleurs d'une bulle : le bord de l'eclat, son coeur et les lettres
struct Style {
    uint8_t edge, core, text;
};
const Style GO_STYLE = {GOOD, LIGHT, GOOD};
const Style STYLES[] = {{BAD, SUN, BAD}, {SKY, LIGHT, BAD}, {LIGHT, BAD, SUN}, {BAD, LIGHT, SKY}, {SUN, SKY, SUN}};

// Une onomatopee de bande dessinee centree en (120, cy) : eclat cerne, trame de points et lettres
// cernees. "t" : l'image depuis son apparition ; elle jaillit, depasse un peu, puis se pose
void bubble(Canvas& g, const char* word, int cy, const Style& style, int t = 9) {
    static const float POP[] = {0.45f, 0.85f, 1.18f};
    const float scale = t < 3 ? POP[t] : 1.0f;
    const int size = 3, width = Pixels::width(word, size), height = 7 * size;
    const float rx = (width / 2 + 22) * scale, ry = (height / 2 + 15) * scale;
    for (int i = 0; i < 40; i++) {  // la trame de points autour
        const uint32_t h = (i + 11) * 2654435761u;
        const float a = (h >> 8 & 1023) * TWO_PI / 1024, r = 1.08f + (h >> 20 & 255) / 900.0f;
        g.fillRect(120 + int(rx * r * cosf(a)), cy + int(ry * r * sinf(a)), 2, 2, BACK);
    }
    splash(g, 120, cy, rx + 3, ry + 3, BACK);
    splash(g, 120, cy, rx, ry, style.edge);
    splash(g, 120, cy, rx * 0.84f, ry * 0.84f, BACK);
    splash(g, 120, cy, rx * 0.84f - 2, ry * 0.84f - 2, style.core);
    if (t < 1) return;
    const int x = 120 - width / 2, y = cy - height / 2;
    for (int dx = -2; dx <= 2; dx += 2) {
        for (int dy = -2; dy <= 2; dy += 2) Pixels::text(g, word, x + dx, y + dy, size, BACK);
    }
    Pixels::text(g, word, x + 3, y + 3, size, BACK);  // l'ombre
    Pixels::text(g, word, x, y, size, style.text);
}

// La bulle "FAUX DEPART", cernee d'orange, du cote du fautif. Deux mots : deux lignes. La police en
// gros pixels n'a pas d'accent (le E accentue est dessine a la main) ni de japonais (police normale)
void foulBubble(Canvas& g, const char* text, bool right, uint8_t edge, int t) {
    static const float POP[] = {0.45f, 0.85f, 1.18f};
    const float scale = t < 3 ? POP[t] : 1.0f;
    String lines[2];
    int accent[2] = {-1, -1}, count = 0;
    bool pixels = true;
    for (const char* c = text; *c; c++) {
        if (*c == ' ' && count == 0) count = 1;
        else if (uint8_t(c[0]) == 0xC3 && uint8_t(c[1]) == 0x89) {  // "E" accent aigu en UTF-8
            accent[count] = lines[count].length();
            lines[count] += 'E';
            c++;
        } else {
            if (uint8_t(*c) >= 0x80) pixels = false;
            lines[count] += *c;
        }
    }
    count++;
    if (!pixels) {
        lines[0] = text;
        count = 1;
    }
    int width = 0;
    g.setTextSize(2);
    for (int i = 0; i < count; i++) {
        width = max(width, pixels ? Pixels::width(lines[i].c_str(), 2) : int(g.textWidth(lines[i])));
    }
    const int rx = min(116, max(50, width / 2 + 16)), cy = 38;
    const int cx = constrain(right ? 180 : 60, rx + 3, 236 - rx);
    splash(g, cx, cy, (rx + 3) * scale, 27 * scale, BACK);
    splash(g, cx, cy, rx * scale, 24 * scale, edge);
    splash(g, cx, cy, rx * 0.86f * scale, 21 * scale, BACK);
    splash(g, cx, cy, (rx * 0.86f - 2) * scale, 19 * scale, BAD);
    for (int i = 0; t >= 1 && i < count; i++) {
        const int y = cy - (count > 1 ? 15 : 7) + i * 17;
        if (!pixels) {
            g.setTextColor(BACK);
            for (int d : {-2, 2}) {
                g.drawCentreString(lines[i], cx + d, y - 1);
                g.drawCentreString(lines[i], cx, y - 1 + d);
            }
            g.setTextColor(LIGHT);
            g.drawCentreString(lines[i], cx, y - 1);
            continue;
        }
        const int x = cx - Pixels::width(lines[i].c_str(), 2) / 2;
        for (int dx = -2; dx <= 2; dx += 2) {
            for (int dy = -2; dy <= 2; dy += 2) Pixels::text(g, lines[i].c_str(), x + dx, y + dy, 2, BACK);
        }
        Pixels::text(g, lines[i].c_str(), x, y, 2, LIGHT);
        if (accent[i] >= 0) {
            const int ax = x + Pixels::width(lines[i].substring(0, accent[i] + 1).c_str(), 2) - 7;
            g.fillRect(ax, y - 4, 5, 4, BACK);
            g.fillRect(ax + 2, y - 3, 2, 2, LIGHT);
        }
    }
    g.setTextSize(1);
}

// La croix rouge sur le personnage fautif
void cross(Canvas& g, int x, int y) {
    for (int pass = 0; pass < 2; pass++) {
        const int radius = pass ? 3 : 5;
        const uint8_t ink = pass ? BAD : BACK;
        thick(g, x - 20, y - 20, x + 20, y + 20, radius, ink);
        thick(g, x - 20, y + 20, x + 20, y - 20, radius, ink);
    }
}

void label(Canvas& g, const String& text, int x, int y, bool right = false) {
    for (int pass = 0; pass < 2; pass++) {
        g.setTextColor(pass ? LIGHT : BACK);
        if (right) g.drawRightString(text, x + 1 - pass, y + 1 - pass);
        else g.drawString(text, x + 1 - pass, y + 1 - pass);
    }
}

// Les manches gagnees et la touche de chacun, par-dessus le decor
void score(Canvas& g, const int* points) {
    for (int player = 0; player < 2; player++) {
        for (int i = 0; i < 5; i++) {
            const int x = player ? 232 - i * 12 : 8 + i * 12;
            g.fillRect(x - 2, 3, 5, 11, BACK);
            g.fillRect(x - 5, 6, 11, 5, BACK);
            star(g, x, 8, 4, i < points[player] ? SUN : GREY);
        }
    }
    label(g, "Ctrl", 5, 119);
    label(g, tr("Space"), 235, 119, true);
}

// ---------------------------------------------------------------- les scenes
// "winner" : 0 a gauche, 1 a droite, -1 tant que personne n'a joue. "t" : image de l'animation.

void western(Canvas& g, int winner, int t) {
    box(g, 0, 0, 239, 55, A);
    box(g, 0, 56, 239, 83, JEANS);
    box(g, 0, 84, 239, 104, BAD);
    g.fillCircle(120, 106, 28, SUN);
    box(g, 0, 105, 239, 134, WOOD);
    box(g, 0, 105, 239, 106, SKIN);
    for (int x : {72, 164}) {  // deux cactus
        box(g, x, 82, x + 5, 108, GOOD);
        box(g, x - 7, 88, x - 5, 98, GOOD);
        box(g, x - 7, 96, x, 98, GOOD);
        box(g, x + 9, 85, x + 11, 95, GOOD);
        box(g, x + 5, 93, x + 11, 95, GOOD);
    }
    for (int player = 0; player < 2; player++) {
        const uint8_t shirt = player ? SKY : THEME;
        const bool down = winner >= 0 && winner != player && t >= 6;
        if (down) sprite(g, COWBOY, 16, player ? 172 : 4, 70, shirt, player, true);
        else sprite(g, COWBOY, 16, player ? 186 : 6, 54, shirt, player);
    }
    if (winner < 0) return;
    const int way = winner ? -1 : 1, from = winner ? 188 : 52;
    if (t < 6) {  // l'eclair du coup de feu et la balle
        g.fillTriangle(from, 85, from + way * (10 + t * 3), 78, from + way * (10 + t * 3), 92, SUN);
        g.fillRect(from + way * t * 26, 84, 10, 3, LIGHT);
    }
    if (t >= 4) burst(g, winner ? 40 : 200, 78, way, t - 4, BAD, 45);
}

// Gros plan. Le visage est decrit en cases de 4 points, regardant a droite ; "look" -1 le retourne
enum Mood { STARE, GRIN, HIT };

void face(Canvas& g, int ox, int oy, uint8_t hair, uint8_t shirt, Mood mood, int look) {
    auto part = [&](int x0, int y0, int x1, int y1, uint8_t ink) {
        const int left = look < 0 ? 21 - x1 : x0;
        g.fillRect(ox + left * 4, oy + y0 * 4, (x1 - x0 + 1) * 4, (y1 - y0 + 1) * 4, ink);
    };
    part(4, 24, 17, 33, shirt);
    part(8, 22, 14, 25, C);
    part(3, 3, 19, 20, SKIN);
    part(5, 2, 17, 23, SKIN);
    part(7, 22, 15, 23, SKIN);
    part(2, 0, 18, 4, hair);
    part(4, -1, 15, 0, hair);
    part(1, 2, 5, 10, hair);
    part(18, 4, 19, 6, hair);
    part(3, 11, 5, 15, C);      // oreille
    part(20, 13, 20, 15, SKIN);  // nez
    if (mood == STARE) {  // sourcils fronces, yeux plisses
        part(9, 8, 13, 9, BACK);
        part(12, 9, 13, 10, BACK);
        part(16, 9, 19, 10, BACK);
        part(10, 11, 11, 12, LIGHT);
        part(12, 11, 13, 12, BACK);
        part(16, 11, 17, 12, LIGHT);
        part(18, 11, 18, 12, BACK);
        part(11, 19, 18, 19, D);
    } else if (mood == GRIN) {
        part(9, 8, 13, 8, BACK);
        part(16, 8, 19, 8, BACK);
        part(10, 11, 13, 11, BACK);
        part(16, 11, 18, 11, BACK);
        part(10, 17, 18, 20, D);
        part(11, 17, 17, 18, LIGHT);
    } else {  // un oeil en croix, la bouche ouverte, la joue qui rougit
        for (int k = 0; k < 4; k++) {
            part(9 + k, 9 + k, 9 + k, 9 + k, BACK);
            part(12 - k, 9 + k, 12 - k, 9 + k, BACK);
        }
        part(16, 9, 19, 13, LIGHT);
        part(17, 11, 18, 12, BACK);
        part(12, 17, 18, 22, D);
        part(13, 21, 16, 22, BAD);
        part(5, 15, 8, 15, E);
        part(4, 16, 9, 20, E);
        part(5, 21, 8, 21, E);
        part(5, 17, 8, 19, BAD);
    }
}

// La main ouverte dans le prolongement du bras, cernee ; "back" la recule le long du bras
void slappingHand(Canvas& g, bool mirror, float back, uint8_t sleeve, int dy) {
    constexpr float UX = 0.819f, UY = -0.574f;  // l'axe du bras : 55 degres depuis la verticale
    auto px = [&](float along, float side) { return int(138 + UX * (along - back) - UY * side); };
    auto py = [&](float along, float side) { return int(106 + dy + UY * (along - back) + UX * side); };
    auto mx = [&](int x) { return mirror ? 239 - x : x; };
    auto quad = [&](float a0, float w0, float a1, float w1, uint8_t ink) {
        g.fillTriangle(mx(px(a0, -w0)), py(a0, -w0), mx(px(a0, w0)), py(a0, w0), mx(px(a1, w1)), py(a1, w1), ink);
        g.fillTriangle(mx(px(a0, -w0)), py(a0, -w0), mx(px(a1, w1)), py(a1, w1), mx(px(a1, -w1)), py(a1, -w1), ink);
    };
    auto finger = [&](float a0, float s0, float a1, float s1, int radius, uint8_t ink) {
        const int x0 = mx(px(a0, s0)), y0 = py(a0, s0), x1 = mx(px(a1, s1)), y1 = py(a1, s1);
        thick(g, x0, y0, x1, y1, radius, ink);
        g.fillCircle(x1, y1, radius, ink);
    };
    static const float SIDES[] = {-20, -6.8f, 6.8f, 20}, LENGTHS[] = {52, 62, 60, 50};
    quad(-130, 20, 0, 14, BACK);
    quad(-130, 18, 0, 12, sleeve);
    for (int pass = 0; pass < 2; pass++) {  // d'abord le contour, plus large, puis la peau
        const int more = pass ? 0 : 2;
        const uint8_t ink = pass ? SKIN : D;
        quad(-more, 12 + more, 28 + more, 24 + more, ink);
        finger(8, -12, 30, -36, 6 + more, ink);  // le pouce
        for (int i = 0; i < 4; i++) finger(24, SIDES[i], LENGTHS[i], SIDES[i] * 1.25f, 5 + more, ink);
    }
    for (int i = 0; i < 3; i++) finger(26, SIDES[i] + 6.6f, 46, (SIDES[i] + 6.6f) * 1.2f, 1, C);
}

void slap(Canvas& g, int winner, int t) {
    const bool won = winner >= 0, mirror = winner == 1, hit = won && t >= 3;
    const int dy = hit && t < 9 ? (t % 2 ? 3 : -3) : 0;  // l'ecran tremble a l'impact
    g.fillScreen(A);
    if (hit) {  // traits d'impact
        for (int i = 0; i < 12; i++) {
            const float a = i * PI / 6;
            thick(g, (mirror ? 88 : 152) + 48 * cosf(a), 84 + 48 * sinf(a), (mirror ? 88 : 152) + 160 * cosf(a),
                  84 + 160 * sinf(a), 2, B);
        }
    }
    for (int player = 0; player < 2; player++) {
        const uint8_t hair = player ? D : WOOD, shirt = player ? SKY : THEME;
        const int look = player ? -1 : 1;
        if (!hit) face(g, player ? 144 : 8, 24, hair, shirt, STARE, look);
        else if (player == winner) face(g, player ? 156 : 0, 28 + dy, hair, shirt, GRIN, look);
        else {  // la tete part sur le cote, puis revient
            const int jolt = max(0, 9 - t) * 2;
            face(g, player ? 156 + jolt : -jolt, 20 + dy, hair, shirt, HIT, look);
        }
    }
    if (!won) return;
    slappingHand(g, mirror, max(0, 3 - t) * 30.0f, mirror ? SKY : THEME, dy);
    if (!hit) return;
    static const int8_t STARS[][2] = {{-6, 12}, {34, 6}, {-14, 28}, {38, 30}, {22, -2}};
    for (int i = 0; i < 5; i++) {  // les etoiles tournent autour de la tete
        const int wobble = int(3 * sinf(t * 0.6f + i * 1.7f));
        const int x = 188 + STARS[i][0] + wobble, y = 24 + STARS[i][1] - wobble;
        star(g, mirror ? 239 - x : x, y, 5, SUN);
    }
    burst(g, mirror ? 34 : 206, 86, mirror ? -1 : 1, t - 3, LIGHT, 14, 2);
}

void samurai(Canvas& g, int winner, int t) {
    g.fillScreen(A);
    g.fillCircle(173, 46, 23, B);
    box(g, 0, 104, 239, 134, C);
    for (int x : {20, 30, 214}) box(g, x, 22, x + 4, 104, E);
    for (int i = 0; i < 30; i++) {  // petales
        const uint32_t h = (i + 7) * 2654435761u;
        g.fillRect((h >> 8) % 238 + (winner >= 0 ? t % 3 : 0), 18 + (h >> 20) % 98, 3, 2, D);
    }
    const bool cut = winner >= 0 && t >= 4;
    // avant le coup les deux sont face a face ; le vainqueur bondit et passe de l'autre cote
    for (int player = 0; player < 2; player++) {
        const uint8_t shirt = player ? SKY : THEME;
        int x = player ? 156 : 36;
        if (winner == player) x += (player ? -1 : 1) * min(t, 4) * 13;
        if (cut && winner != player && t >= 14) sprite(g, SWORDSMAN, 14, player ? 176 : 8, 70, shirt, player, true);
        else {
            sprite(g, SWORDSMAN, 14, x, 52, shirt, player);
            const int hand = player ? x + 12 : x + 36, way = player ? -1 : 1;
            thick(g, hand, 81, hand + way * (winner == player ? 44 : 26), winner == player && cut ? 92 : 58, 1, LIGHT);
        }
    }
    if (!cut) return;
    if (t < 9) thick(g, winner ? 228 : 12, 40, winner ? 12 : 228, 112, t < 6 ? 2 : 0, LIGHT);  // la taille
    burst(g, winner ? 64 : 176, 78, winner ? -1 : 1, t - 4, BAD, 40);
}

void pie(Canvas& g, int winner, int t) {
    g.fillScreen(A);
    for (int i = 0; i < 10; i++) g.fillTriangle(i * 24, 0, i * 24 + 24, 0, i * 24 + 12, 16, i % 2 ? BAD : LIGHT);
    box(g, 0, 104, 239, 134, B);
    const bool splat = winner >= 0 && t >= 6;
    const int way = winner ? -1 : 1;
    for (int player = 0; player < 2; player++) {
        const int recoil = splat && winner != player ? way * min(t - 6, 4) * 3 : 0;
        sprite(g, GUY, 14, (player ? 170 : 22) + recoil, 52, player ? SKY : THEME, player);
    }
    auto tin = [&](int x, int y) {  // la tarte : creme, cerise
        g.fillEllipse(x, y, 13, 9, LIGHT);
        box(g, x - 13, y + 6, x + 13, y + 9, WOOD);
        g.fillCircle(x, y - 8, 3, BAD);
    };
    if (winner < 0) {
        tin(68, 74);
        tin(171, 74);
        return;
    }
    const int aim = winner ? 46 : 194;
    if (!splat) {  // elle vole
        const int from = winner ? 171 : 68;
        tin(from + (aim - from) * t / 6, 74 - int(40 * sinf(PI * t / 6)) - t * 2);
        return;
    }
    const int slide = min((t - 6) / 2, 10);
    g.fillEllipse(aim, 64 + slide, 18, 15, LIGHT);
    box(g, aim - 11, 76 + slide, aim - 7, 88 + slide * 2, LIGHT);  // ca coule
    g.fillCircle(aim + way * 3, 66 + slide * 2, 3, BAD);
    burst(g, aim, 62, way, t - 6, LIGHT, 30, 4);
    burst(g, aim, 62, -way, t - 6, LIGHT, 10);
}

void cake(Canvas& g, int winner, int t) {
    g.fillScreen(A);
    box(g, 60, 88, 180, 96, LIGHT);  // la table
    box(g, 70, 97, 76, 124, WOOD);
    box(g, 164, 97, 170, 124, WOOD);
    for (int player = 0; player < 2; player++) sprite(g, GUY, 14, player ? 176 : 16, 58, player ? SKY : THEME, player);
    auto sweet = [&](int x, int y) {
        box(g, x - 16, y, x + 16, y + 17, B);
        box(g, x - 16, y - 4, x + 16, y + 2, LIGHT);
        g.fillCircle(x, y - 9, 4, BAD);
    };
    if (winner < 0) {  // les deux mains s'approchent
        box(g, 52, 80, 92, 85, SKIN);
        box(g, 148, 80, 188, 85, SKIN);
        sweet(120, 70);
        return;
    }
    // le bras file vers le gateau (images 0 a 5), puis le rapporte a la bouche (5 a 12)
    const int mouth = winner ? 196 : 44, shoulder = winner ? 184 : 56;
    const int hand = t < 5 ? shoulder + (120 - shoulder) * t / 5 : 120 + (mouth - 120) * min(t - 5, 7) / 7;
    const int y = t < 5 ? 82 : 82 - min(t - 5, 7) * 2;
    thick(g, shoulder, 82, hand, y, 2, SKIN);
    if (t < 5) sweet(120, 70);
    else if (t < 13) sweet(hand, y - 12);
    else burst(g, mouth, 70, winner ? -1 : 1, t - 13, B, 22);  // les miettes
    // la mine deconfite de l'autre : une larme
    if (t >= 10) {
        const int x = winner ? 42 : 196;
        box(g, x, 66 + (t % 8), x + 2, 70 + (t % 8), SKY);
    }
}

void (*const DRAW[])(Canvas&, int, int) = {western, slap, samurai, pie, cake};
const char* const WORDS[] = {"BANG!", "PAF!", "SLASH!", "SPLAT!", "MIAM!"};
// Faux depart : ou barrer chaque personnage (gauche, droite), et une case de palette que la scene
// figee n'emploie pas, pour y mettre l'orange
const int CROSS[SCENES][3] = {{30, 210, 90}, {52, 188, 92}, {60, 180, 88}, {46, 194, 88}, {36, 196, 90}};
const uint8_t SPARE[SCENES] = {C, B, GOOD, C, C};

// Le decor et le score ; le mot est pose par l'appelant
void paint(Canvas& g, int scene, const int* points, int winner, int t) {
    DRAW[scene](g, winner, t);
    score(g, points);
}

void usePalette(Canvas& g, int scene) {
    for (int i = 0; i < 5; i++) g.setPaletteColor(A + i, PALETTES[scene][i]);
}

// ---------------------------------------------------------------- les sons

// Le son de la scene, calcule dans un seul tampon avant la manche (le western : coup de feu)
class Sound {
  public:
    static constexpr int RATE = 11025, SIZE = 7000, CHANNEL = 1;
    Sound() : samples(new (std::nothrow) int16_t[SIZE]) {}
    ~Sound() { stop(); }  // le haut-parleur ne doit plus lire le tampon quand il est rendu

    void make(int scene) {
        stop();
        if (!samples) return;
        memset(samples.get(), 0, SIZE * sizeof(int16_t));
        length = 0;
        if (scene == WESTERN) gunshot();
        else if (scene == SLAP) {  // claque et toupie
            gain = 28000 / 0.741f;
            noise(0, 180, 30, 0.8f, 0.2f);
            tone(110, 520, 700, 250, 400, 0.45f, 0.18f, 11);
        } else if (scene == SAMURAI) {  // le sabre qui fend
            gain = 28000 / 0.673f;
            noise(0, 260, 130, 0.7f, 0.45f, 120, 1.5f);
            noise(150, 120, 30, 1.0f, 0.6f);
        } else if (scene == PIE) {  // splat et gouttes
            gain = 28000 / 0.949f;
            noise(0, 220, 55, 0.3f, 0.03f, 0, 2.0f);
            tone(260, 45, 380, 900, 25, 0.5f);
            tone(370, 45, 300, 750, 25, 0.4f);
            tone(500, 45, 420, 980, 25, 0.3f);
        } else if (scene == SCENES) {  // pas une scene : le sifflet d'arbitre du faux depart
            gain = 24000;
            tone(0, 70, 2300, 2500, 1e9f, 1, 0.08f, 35);
            tone(110, 360, 2400, 2250, 1e9f, 1, 0.08f, 35);
        } else {  // gloups
            gain = 28000 / 0.891f;
            noise(0, 50, 16, 0.8f, 0.3f);
            tone(150, 160, 520, 130, 140, 0.9f);
            tone(330, 110, 150, 330, 60, 0.8f);
        }
    }
    void play() {
        if (samples && length) M5Cardputer.Speaker.playRaw(samples.get(), length, RATE, false, 1, CHANNEL, true);
    }

  private:
    std::unique_ptr<int16_t[]> samples;
    int length = 0;
    float gain = 1;

    void stop() {
        M5Cardputer.Speaker.stop(CHANNEL);
        while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
    }
    void add(int at, float value) {
        if (at >= SIZE) return;
        samples[at] = int16_t(constrain(samples[at] + value * gain, -32000.0f, 32000.0f));
        length = max(length, at + 1);
    }
    // Bruit filtre : "low" petit = plus grave, "high" retire les graves ; durees en ms
    void noise(int start, int ms, float decay, float low, float high, float attack = 0, float amp = 1) {
        float a = 0, b = 0;
        for (int i = 0; i < ms * RATE / 1000; i++) {
            const float t = i * 1000.0f / RATE;
            a += low * ((int(esp_random() % 2001) - 1000) / 1000.0f - a);
            b += high * (a - b);
            const float rise = attack ? min(1.0f, t / attack) : 1;
            add(start * RATE / 1000 + i, (a - b) * expf(-t / decay) * rise * amp);
        }
    }
    // Sinus qui glisse de f0 a f1, avec un vibrato
    void tone(int start, int ms, float f0, float f1, float decay, float amp, float vib = 0, float vibRate = 0) {
        const int count = ms * RATE / 1000;
        float phase = 0;
        for (int i = 0; i < count; i++) {
            const float t = i * 1000.0f / RATE;
            const float f = f0 * powf(f1 / f0, float(i) / count) * (1 + vib * sinf(TWO_PI * vibRate * t / 1000));
            phase += f / RATE;
            phase -= int(phase);
            const float shape = expf(-t / decay) * min(1.0f, t) * min(1.0f, (count - i) / 60.0f);
            add(start * RATE / 1000 + i, sinf(TWO_PI * phase) * shape * amp);
        }
    }
    void gunshot() {  // un claquement sec, puis une detonation grave qui roule
        gain = 1;
        float low = 0, low2 = 0;
        for (int i = 0; i < 5000; i++) {
            const float n = int(esp_random() % 2001) - 1000;
            low += 0.12f * (n - low);
            low2 += 0.12f * (low - low2);
            add(i, n * 30 * expf(-i / 110.0f) + low2 * 150 * expf(-i / 1100.0f));
        }
    }
};
// L'image de l'animation ou part le son : au coup, a l'impact...
constexpr int CUE[] = {0, 3, 0, 6, 5};

// ---------------------------------------------------------------- la partie

// Fn + Aa : les touches et la regle. Faux : Esc, on quitte le jeu
bool showHelp() {
    static const char* const LINES[] = {"Left : Ctrl    Right : Space",
                                        "Press first when GO appears.",
                                        "Too early : point for the other.",
                                        "5 points win.",
                                        "Scene : Left / Right, Enter",
                                        "Del : Back",
                                        "Fn + Up / Down, - / + : Volume"};
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0, false);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.enter) return true;
        for (char c : keys.word) {
            if (Player::isEscape(c)) return false;
            if (c == CardputerWifi::HELP_KEY) return true;
        }
        delay(10);
    }
}

bool helpAsked(const CardputerWifi::Keys& keys) {
    for (char c : keys.word) {
        if (c == CardputerWifi::HELP_KEY) return true;
    }
    return false;
}

// Gauche / droite : la scene, montree en fond ; Entree : jouer ; false si on part
bool chooseScene(Canvas& g, int& choice) {
    for (;;) {
        static const int NONE[2] = {0, 0};
        const int shown = choice == SCENES ? WESTERN : choice;
        if (choice == SCENES) {  // au hasard : un point d'interrogation, pas de decor
            g.fillScreen(BACK);
            g.setTextColor(SUN);
            g.setTextSize(3);
            g.drawCentreString("?", 120, 20);
            g.setTextSize(1);
        } else {
            usePalette(g, shown);
            paint(g, shown, NONE, -1, 0);
        }
        g.fillRoundRect(40, 50, 160, 24, 4, BACK);
        g.drawRoundRect(40, 50, 160, 24, 4, LIGHT);
        g.setTextColor(LIGHT);
        g.drawCentreString(tr(NAMES[choice]), 120, 54);
        g.fillTriangle(22, 62, 32, 53, 32, 71, LIGHT);
        g.fillTriangle(218, 62, 208, 53, 208, 71, LIGHT);
        g.show();
        for (;;) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (leaving(keys)) return false;
            if (helpAsked(keys)) {
                if (!showHelp()) return false;
                break;
            }
            if (keys.enter) return true;
            int step = 0;
            for (char c : keys.word) step = c == ',' ? SCENES : c == '/' ? 1 : step;
            if (step) {
                choice = (choice + step) % (SCENES + 1);
                break;
            }
            delay(15);
        }
    }
}

bool held() { return M5Cardputer.Keyboard.keysState().ctrl || M5Cardputer.Keyboard.keysState().space; }

}  // namespace

void runReflexDuel() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Reflex Duel");
    static const char* const RULES[] = {"Two players, one key each :", "Left : Ctrl    Right : Space",
                                        "Press first when GO appears.", "Too early : point for the other.",
                                        "5 points win."};
    if (!intro("REFLEX DUEL", RULES, 5)) return;
    Sound sound;
    int choice = WESTERN;
    for (;;) {
        if (!chooseScene(g, choice)) return;
        int points[2] = {0, 0};
        int scene = -1;
        while (points[0] < 5 && points[1] < 5) {
            // Au hasard : une autre scene a chaque manche
            const int next = choice < SCENES ? choice
                             : scene < 0     ? int(esp_random() % SCENES)
                                             : int(scene + 1 + esp_random() % (SCENES - 1)) % SCENES;
            if (next != scene) {
                scene = next;
                usePalette(g, scene);
                sound.make(scene);
            }
            paint(g, scene, points, -1, 0);
            g.show();
            // Les deux touches doivent etre lachees avant de repartir
            // Le clavier ne rend qu'un evenement par lecture : on attend 200 ms sans touche, pour qu'un
            // appui reste en attente ne soit pas compte dans la manche qui commence
            for (uint32_t freeAt = millis(); millis() - freeAt < 200;) {
                if (leaving(CardputerWifi::readKeys())) return;
                if (held()) freeAt = millis();
                delay(2);
            }
            const uint32_t start = millis(), go = 1500 + esp_random() % 3500;
            uint32_t shownAt = 0;
            bool shown = false, cleared = false, early = false;
            int winner = -1;
            bool paused = false;  // l'aide a ete ouverte : la manche est rejouee
            while (winner < 0) {
                const CardputerWifi::Keys keys = CardputerWifi::readKeys();
                if (leaving(keys)) return;
                if (helpAsked(keys)) {
                    if (!showHelp()) return;
                    paused = true;
                    break;
                }
                const bool a = M5Cardputer.Keyboard.keysState().ctrl, b = M5Cardputer.Keyboard.keysState().space;
                if (a != b) {
                    early = !shown;
                    winner = a != early ? 0 : 1;  // trop tot : le point va a l'autre
                } else if (a && b) {
                    break;  // ensemble : on rejoue la manche
                } else if (!shown && millis() - start >= go) {
                    // touches lues plus haut, toutes relachees : un appui d'avant GO n'est jamais compte apres
                    shown = true;
                    paint(g, scene, points, -1, 0);
                    bubble(g, "GO!", 67, GO_STYLE);
                    g.show();
                    shownAt = millis();
                    beep(1900, 120);
                } else if (shown && !cleared && millis() - shownAt >= 300) {
                    cleared = true;  // "GO !" ne reste que 300 ms
                    paint(g, scene, points, -1, 0);
                    g.show();
                }
                delay(1);
            }
            if (paused) continue;
            if (winner < 0) {  // egalite : un grand "="
                paint(g, scene, points, -1, 0);
                for (int y : {54, 72}) {
                    g.fillRect(100, y + 2, 44, 9, BACK);
                    g.fillRect(98, y, 44, 9, SUN);
                }
                g.show();
            } else if (early) {  // faux depart : la scene reste figee, le fautif est barre
                points[winner]++;
                const int fault = 1 - winner;
                const uint8_t spare = SPARE[scene];
                g.setPaletteColor(spare, uint32_t(0xFF8C00));
                sound.make(SCENES);
                sound.play();
                for (int t = 0; t < 30; t++) {
                    paint(g, scene, points, -1, 0);
                    cross(g, CROSS[scene][fault], CROSS[scene][2]);
                    foulBubble(g, tr(N_("FALSE START")), fault, spare, t);
                    g.show();
                    delay(35);
                }
                usePalette(g, scene);  // rendre les couleurs de la scene, et le vert des jeux
                g.setPaletteColor(GOOD, uint16_t(TFT_GREEN));
                if (!wait(900)) return;
                sound.make(scene);  // remettre le son de la scene dans le tampon, une fois le sifflet fini
                continue;
            } else {
                points[winner]++;
                const char* word = WORDS[scene];
                // La bulle laisse voir l'action : au milieu quand il est libre, sinon au-dessus
                static const int HEIGHTS[] = {55, 24, 32, 34, 32};
                for (int t = 0; t < 30; t++) {
                    paint(g, scene, points, winner, t);
                    bubble(g, word, HEIGHTS[scene], STYLES[scene], t);
                    g.show();
                    if (t == CUE[scene]) sound.play();
                    delay(35);
                }
            }
            if (!wait(900)) return;
        }
        if (!again(points[1] >= 5 ? N_("Space wins !") : N_("Ctrl wins !"),
                   String(points[0]) + "  -  " + String(points[1]))) {
            return;
        }
    }
}
