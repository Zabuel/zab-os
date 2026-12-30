// La vue de la route facon GPS. Rien ne depend d'Arduino : "g" est l'ecran (ou un faux
// ecran sur le PC) et "label(texte, centre, haut, couleur)" ecrit en petits caracteres.
#pragma once

#include <math.h>
#include <stdint.h>

#include "carsound.h"

namespace car {

struct View {
    int context = CITY, next = CITY, weather = CALM, ahead = NONE, aheadValue = 0;
    int metres = 500, limit = 50;
    bool aheadLeft = false, tunnel = false, waiting = false, green = false;
    int hold = -1;        // avancement de la manoeuvre en cours, 0 a 1000
    float hour = 13;     // heure locale, 0 a 24 : la place du soleil et la clarte
    int yearDay = 0;     // jour de l'annee, pour la duree du jour
    bool dst = false;    // heure d'ete
    int car[6] = {};
    float carAt[6] = {};  // metres devant nous
    float travelled = 0;  // metres parcourus, pour faire defiler le decor
    uint32_t now = 0;
    uint16_t accent = 0x07FF;
};

namespace view {

constexpr uint16_t SKY = 0x0845, GRASS = 0x0961, ASPHALT = 0x2124, LINE = 0xC618, WHITE_ = 0xFFFF, BLACK_ = 0x0000,
                   RED_ = 0xE0E3, GREEN_ = 0x07E0, GREY = 0x7BEF, DARK = 0x39E7, BLUE = 0x1A9C, TRUNK = 0x6A45,
                   LEAF = 0x2444, LEAF2 = 0x1B23, LIT = 0xFE8A, WALL1 = 0x2945, WALL2 = 0x18C3;
constexpr int HORIZON = 52, BOTTOM = 112;

// ------------------------------------------------------------ heure et ciel

// Ou l'on en est du jour, en France : midi solaire vers 12 h 50 (13 h 50 l'ete), et des
// jours d'environ 8 h 20 en decembre a 16 h en juin
struct Daylight {
    float edge;      // heures qui separent du lever ou du coucher ; negatif la nuit
    float light;     // 0 la nuit, 1 en plein jour
    float twilight;  // 1 au plus fort de l'aube ou du crepuscule
    float progress;  // course du soleil, ou de la lune la nuit : 0 a gauche, 1 a droite
    bool morning;
};

inline float unit(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

inline Daylight daylight(float hour, int yearDay, bool dst) {
    const float noon = 12.85f + (dst ? 1 : 0), half = 6.1f + 1.95f * cosf(6.2832f * (yearDay - 172) / 365);
    float from = hour - noon;
    if (from > 12) from -= 24;
    if (from < -12) from += 24;
    Daylight d;
    d.edge = half - fabsf(from);
    d.light = unit((d.edge + 0.6f) / 1.6f);
    d.twilight = unit(1.3f * (1 - fabsf(d.edge - 0.15f) / 1.2f));
    d.morning = from < 0;
    if (d.edge >= -0.25f) d.progress = unit((from + half) / (2 * half));
    else d.progress = unit((from > 0 ? from - half : from + 24 - half) / (24 - 2 * half));
    return d;
}

struct Rgb {
    float r, g, b;
};
inline Rgb mix(const Rgb& a, const Rgb& b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline uint16_t pack(const Rgb& c) {
    const int r = c.r < 0 ? 0 : c.r > 255 ? 255 : int(c.r), g = c.g < 0 ? 0 : c.g > 255 ? 255 : int(c.g);
    const int b = c.b < 0 ? 0 : c.b > 255 ? 255 : int(c.b);
    return uint16_t((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}
inline Rgb unpack(uint16_t c) { return {float(c >> 11) * 255 / 31, float((c >> 5) & 63) * 255 / 63, float(c & 31) * 255 / 31}; }

// Haut, milieu et bas du ciel : clair, pluie, orage ; la nuit, le jour, a l'aube, au couchant
struct Stops {
    Rgb top, middle, low;
};
inline Stops skyStops(const Daylight& d, int weather) {
    static const Stops NIGHT[] = {{{2, 4, 24}, {8, 12, 40}, {18, 22, 58}},
                                  {{26, 28, 38}, {34, 36, 48}, {44, 46, 58}},
                                  {{10, 10, 16}, {18, 18, 26}, {30, 28, 38}}};
    static const Stops DAY[] = {{{50, 120, 225}, {105, 175, 245}, {180, 225, 250}},
                                {{160, 170, 182}, {182, 190, 200}, {208, 212, 218}},
                                {{58, 62, 74}, {78, 82, 94}, {108, 110, 120}}};
    static const Stops DAWN[] = {{{120, 125, 210}, {245, 165, 205}, {255, 218, 165}},
                                 {{135, 130, 165}, {190, 160, 180}, {228, 192, 180}},
                                 {{52, 44, 78}, {100, 70, 100}, {158, 108, 112}}};
    static const Stops DUSK[] = {{{75, 40, 125}, {222, 85, 145}, {255, 148, 62}},
                                 {{105, 85, 130}, {165, 115, 140}, {215, 155, 135}},
                                 {{45, 28, 64}, {92, 48, 82}, {160, 84, 70}}};
    const int w = weather == STORM ? 2 : weather == DRIZZLE ? 1 : 0;
    const Stops& glow = d.morning ? DAWN[w] : DUSK[w];
    Stops s = {mix(NIGHT[w].top, DAY[w].top, d.light), mix(NIGHT[w].middle, DAY[w].middle, d.light),
               mix(NIGHT[w].low, DAY[w].low, d.light)};
    s = {mix(s.top, glow.top, d.twilight), mix(s.middle, glow.middle, d.twilight), mix(s.low, glow.low, d.twilight)};
    return s;
}
inline Rgb skyAt(const Stops& s, int y) {  // y : ligne de l'ecran entre 30 et l'horizon
    const float t = unit((y - 30) / float(HORIZON - 31));
    return t < 0.55f ? mix(s.top, s.middle, t / 0.55f) : mix(s.middle, s.low, (t - 0.55f) / 0.45f);
}

// Le ciel : degrade, etoiles, soleil ou lune, nuages. Le sol, dessine ensuite, cache le bas
template <class G>
void sky(G& g, const Daylight& d, int weather, int ox, int oy) {
    const Stops s = skyStops(d, weather);
    for (int y = 30; y < HORIZON; y += 2) g.fillRect(ox, y + oy, 240, 2, pack(skyAt(s, y)));
    const bool clear = weather != DRIZZLE && weather != STORM;
    if (clear) {
        if (d.light < 0.5f) {
            for (int i = 0; i < 22; i++) {
                const int x = (i * 71 + 13) % 240, y = 32 + (i * 37) % 18;
                g.drawPixel(x + ox, y + oy, pack(mix({200, 205, 225}, skyAt(s, y), d.light * 2)));
            }
        }
        if (d.edge >= -0.25f) {
            const float high = sinf(3.14159f * d.progress);
            const int x = 52 + int(172 * d.progress);
            const int y = HORIZON + 1 - int(15 * sqrtf(high > 0 ? high : 0)) + (d.edge < 0 ? int(-d.edge * 16) : 0);
            const Rgb sun = mix({255, 105, 70}, {255, 238, 120}, unit(d.edge / 1.8f));
            if (d.twilight > 0.1f) {  // halo
                g.fillCircle(x + ox, y + oy, 11, pack(mix(skyAt(s, y), sun, 0.25f)));
                g.fillCircle(x + ox, y + oy, 8, pack(mix(skyAt(s, y), sun, 0.5f)));
            }
            g.fillCircle(x + ox, y + oy, 5, pack(sun));
        } else {
            const int x = 52 + int(172 * d.progress), y = 50 - int(13 * sinf(3.14159f * d.progress));
            g.fillCircle(x + ox, y + oy, 5, pack({235, 232, 200}));
            g.fillCircle(x + 3 + ox, y - 2 + oy, 5, pack(skyAt(s, y - 2)));  // croissant
        }
    }
    // Nuages : roses et violets a l'aube et au couchant, gris quand il pleut
    if (clear && d.twilight < 0.15f) return;
    Rgb top, under;
    if (clear) {
        top = d.morning ? Rgb{255, 196, 215} : Rgb{255, 128, 150};
        under = d.morning ? Rgb{190, 160, 225} : Rgb{130, 66, 150};
        top = mix(skyAt(s, 38), top, d.twilight);
        under = mix(skyAt(s, 38), under, d.twilight);
    } else {
        top = mix(s.top, weather == STORM ? Rgb{20, 20, 30} : Rgb{255, 255, 255}, weather == STORM ? 0.45f : 0.3f);
        under = mix(s.top, {0, 0, 0}, 0.2f);
    }
    static const int16_t CLOUDS[][3] = {{58, 36, 30}, {118, 43, 22}, {168, 33, 36}, {214, 45, 18}, {12, 32, 34}};
    const int count = clear ? 4 : 5;
    for (int i = 0; i < count; i++) {
        const int x = CLOUDS[i][0] + ox, y = CLOUDS[i][1] + oy, w = CLOUDS[i][2];
        g.fillRect(x + w / 4, y - 2, w / 2, 2, pack(top));
        g.fillRect(x, y, w, 2, pack(top));
        g.fillRect(x + w / 6, y + 2, w - w / 4, 2, pack(under));
    }
}

// Le decor passe par ici : clair et vif le jour, sombre la nuit, rechauffe a l'aube et au soir.
// Ce qui eclaire (feux, neons, couleur choisie) reste tel quel
template <class G>
struct Shade {
    G& g;
    Daylight d;
    int weather;
    uint16_t accent;
    bool windows;  // les fenetres et lampadaires (LIT) s'eteignent le jour

    uint16_t tone(uint16_t c) const {
        if (c == BLACK_ || c == RED_ || c == GREEN_ || c == accent) return c;
        if (c == LIT) return windows && d.light > 0.6f ? pack({105, 135, 160}) : c;
        const float power = weather == STORM ? 0.35f : weather == DRIZZLE ? 0.65f : 1;
        Rgb out = unpack(c);
        if (c == GRASS) {
            out = mix(out, {70, 150, 55}, d.light * power);
        } else {
            const float gain = 1 + 0.9f * d.light * power, lift = 18 * d.light * power;
            out = {out.r * gain + lift, out.g * gain + lift, out.b * gain + lift};
        }
        out = mix(out, d.morning ? Rgb{215, 140, 165} : Rgb{230, 105, 70}, 0.22f * d.twilight * power);
        return pack(out);
    }
    void fillRect(int x, int y, int w, int h, uint16_t c) { g.fillRect(x, y, w, h, tone(c)); }
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) { g.fillTriangle(x0, y0, x1, y1, x2, y2, tone(c)); }
    void fillCircle(int x, int y, int r, uint16_t c) { g.fillCircle(x, y, r, tone(c)); }
    void fillEllipse(int x, int y, int rx, int ry, uint16_t c) { g.fillEllipse(x, y, rx, ry, tone(c)); }
    void fillArc(int x, int y, int r0, int r1, float a0, float a1, uint16_t c) { g.fillArc(x, y, r0, r1, a0, a1, tone(c)); }
    void drawLine(int x0, int y0, int x1, int y1, uint16_t c) { g.drawLine(x0, y0, x1, y1, tone(c)); }
    void drawWideLine(int x0, int y0, int x1, int y1, float r, uint16_t c) { g.drawWideLine(x0, y0, x1, y1, r, tone(c)); }
};

// Un meme objet a la meme apparence d'une image a l'autre
inline uint32_t hash(int n) {
    uint32_t h = uint32_t(n) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    return h ^ (h >> 13);
}

// Profondeur sur l'ecran d'un point a "z" metres : 1 devant la voiture, 0 a l'horizon
inline float depth(float z, float k = 14) { return k / (k + (z > 0 ? z : 0)); }

struct Road {
    float bend;
    int y(float t) const { return HORIZON + int((BOTTOM - HORIZON) * t); }
    int middle(float t) const { return 120 + int(bend * (1 - t) * (1 - t)); }
    int half(float t) const { return 3 + int(95 * t); }
};

// Octogone trace ligne par ligne : des triangles arrondis chacun de leur cote laisseraient
// le rouge mordre sur la bordure. "a" : distance du centre aux cotes droits.
template <class G>
void octagon(G& g, int x, int y, int a, uint16_t color) {
    const int corner = int(lroundf(a * 1.41421f));  // les cotes en biais : |dx| + |dy| <= corner
    for (int dy = -a; dy <= a; dy++) {
        const int rest = corner - (dy < 0 ? -dy : dy), half = rest < a ? rest : a;
        g.fillRect(x - half, y + dy, 2 * half + 1, 1, color);
    }
}

template <class G, class L>
void stopSign(G& g, L label, int x, int y, int r) {
    const int a = int(lroundf(r * 0.924f));
    octagon(g, x, y, a, WHITE_);
    octagon(g, x, y, a - (r > 7 ? 2 : 1), RED_);
    if (r >= 16) label("STOP", x + 1, y - 3, WHITE_);
}

template <class G>
void trafficLight(G& g, int x, int y, int r, bool green) {  // "y" : centre du boitier
    g.fillRoundRect(x - r - 2, y - 3 * r - 3, 2 * r + 5, 6 * r + 7, 3, BLACK_);
    g.drawRoundRect(x - r - 2, y - 3 * r - 3, 2 * r + 5, 6 * r + 7, 3, GREY);
    g.fillCircle(x, y - 2 * r, r, green ? 0x4000 : RED_);
    g.fillCircle(x, y, r, 0x4200);
    g.fillCircle(x, y + 2 * r, r, green ? GREEN_ : 0x0180);
}

template <class G>
void tree(G& g, int x, int base, float t, uint32_t h) {
    const int tall = 4 + int((h % 5 + 8) * 6 * t), wide = 2 + tall / 4;
    g.fillRect(x - 1 - int(t), base - tall / 3, 2 + int(2 * t), tall / 3 + 1, TRUNK);
    if (h & 32) {  // sapin
        g.fillTriangle(x, base - tall, x - wide, base - tall / 4, x + wide, base - tall / 4, LEAF2);
    } else {
        g.fillCircle(x, base - tall * 2 / 3, wide, LEAF);
        g.fillCircle(x - wide / 2, base - tall / 2, wide * 2 / 3, LEAF2);
    }
}

template <class G>
void house(G& g, int x, int base, float t, uint32_t h, int side) {
    static const uint16_t WALLS[] = {0x8430, 0x9B8A, 0x632C, 0xAD11};
    const bool tall = (h >> 8) % 4 == 0;  // petit immeuble
    const int w = 3 + int((tall ? 34 : 46) * t), high = 3 + int((tall ? 62 : 30) * t);
    const int left = side < 0 ? x - w : x, top = base - high;
    g.fillRect(left, top, w, high, WALLS[(h >> 3) % 4]);
    if (tall) g.fillRect(left, top, w, 2, DARK);
    else g.fillTriangle(left - 1, top, left + w / 2, top - high / 2, left + w, top, 0x8186);
    if (t < 0.2f) return;
    const int cell = w / 4 + 1, rows = tall ? 3 : 1;
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < 2; col++) {
            const bool lit = (h >> (10 + row * 2 + col)) & 1;
            g.fillRect(left + cell / 2 + col * (cell * 2), top + high / 6 + row * (high / (rows + 1)), cell,
                       high / (rows + 3) + 1, lit ? LIT : DARK);
        }
    }
}

// Ou se trouve la prochaine intersection de campagne ; 0 : pas d'intersection a cet endroit
inline int junctionSide(int k) {
    const uint32_t h = hash(k * 31 + 5);
    return h % 100 < 55 ? ((h & 256) ? 1 : -1) : 0;
}
constexpr float JUNCTION = 170, GANTRY = 480;

template <class G>
void junctions(G& g, const View& v, const Road& road, int ox, int oy) {
    for (int k = int(v.travelled / JUNCTION) + 2; k >= int(v.travelled / JUNCTION); k--) {
        const float at = (k + 0.5f) * JUNCTION - v.travelled;
        const int side = junctionSide(k);
        // jamais pres de la fin du troncon, ou se trouvent les vrais evenements
        if (!side || at < -9 || at > 70 || at > v.metres - 30) continue;
        const float near = depth(at), far = depth(at + 16);
        const int y0 = road.y(far), y1 = road.y(near) + 1;
        const int e0 = road.middle(far) + side * (road.half(far) - 2), e1 = road.middle(near) + side * (road.half(near) - 2);
        const int out = side < 0 ? 0 : 239;
        g.fillTriangle(e0 + ox, y0 + oy, out + ox, y0 + oy, e1 + ox, y1 + oy, 0x39C7);
        g.fillTriangle(out + ox, y0 + oy, out + ox, y1 + oy, e1 + ox, y1 + oy, 0x39C7);
        g.drawLine(e0 + ox, y0 + oy, out + ox, y0 + oy, LINE);
        g.drawLine(e1 + ox, y1 + oy, out + ox, y1 + oy, LINE);
        for (int x = e1 + side * 6; x > 4 && x < 236; x += side * 12) {  // axe de la route qui coupe
            g.fillRect(x - 3 + ox, (y0 + y1) / 2 + oy, 6, 1, LINE);
        }
    }
}

// Panneau de direction a l'entree d'un carrefour : fleche vers la route qui coupe et
// deux lignes de "texte"
template <class G>
void junctionSigns(G& g, const View& v, const Road& road, int ox, int oy) {
    for (int k = int(v.travelled / JUNCTION) + 1; k >= int(v.travelled / JUNCTION); k--) {
        const float at = (k + 0.5f) * JUNCTION - v.travelled;
        const int side = junctionSide(k);
        if (!side || at < 0 || at > 70 || at > v.metres - 30) continue;
        const float t = depth(at - 2);
        const int w = 10 + int(14 * t), h = t > 0.55f ? 9 : 7;  // impair : la fleche a un vrai milieu  // chacun des deux panneaux
        const int inner = road.middle(t) + side * (road.half(t) + 2);
        const int left = (side > 0 ? inner : (inner - w > 41 ? inner - w : 41)) + ox,  // a droite de la limite
                   top = road.y(t) - 2 * h - 3 - int(7 * t) + oy;
        g.fillRect(left + w / 2 - 1, top + h, 2, road.y(t) + oy - top - h, GREY);
        for (int i = 0; i < 2; i++) {
            const int y = top + i * (h + 1);
            g.fillRect(left, y, w, h, BLACK_);
            g.fillRect(left + 1, y + 1, w - 2, h - 2, WHITE_);
        }
        // en haut : le numero de la route sur fond jaune et la fleche, du cote du carrefour
        // fleche horizontale, pointee vers la route qui coupe
        const int tip = side > 0 ? left + w - 3 : left + 2, mid = top + h / 2;
        const int size = h / 2 - 2;  // un pixel de blanc au-dessus et au-dessous
        g.fillRect(side > 0 ? left + 3 : left + w - 3 - w / 3, mid - (size > 1), w / 3, size > 1 ? 3 : 1, 0xFFE0);
        // dessinee colonne par colonne : identique au-dessus et au-dessous de son axe
        for (int i = 0; i <= size; i++) g.fillRect(tip - side * i, mid - i, 1, 2 * i + 1, BLACK_);
        g.fillRect(side > 0 ? tip - size - 3 : tip + size + 1, mid, 3, 1, BLACK_);
        // en bas : deux lignes fines
        const int line = top + h + 1 + h / 2;
        g.fillRect(left + 3, line - 1, w - 6, 1, BLACK_);
        g.fillRect(left + 3, line + 1, w / 3, 1, BLACK_);
        g.fillRect(left + 5 + w / 3, line + 1, w - 8 - w / 3, 1, BLACK_);
    }
}

// Maisons, arbres, glissieres : de plus loin au plus proche
template <class G>
void scenery(G& g, const View& v, const Road& road, int ox, int oy) {
    const float spacing = 8;
    const int first = int(v.travelled / spacing);
    for (int k = first + 22; k >= first; k--) {
        const float z = k * spacing - v.travelled;
        if (z < 0) continue;
        const int place = z > v.metres ? v.next : v.context;
        const float t = depth(z);
        const int y = road.y(t), middle = road.middle(t), half = road.half(t);
        for (int side = -1; side <= 1; side += 2) {
            const uint32_t h = hash(k * 2 + (side > 0));
            const int edge = middle + side * (half + 3 + int(8 * t));
            const int x = edge + side * int((h % 40) * t);
            if (place == CITY) {
                if (k % 2 == 0 && h % 100 < 75) house(g, x + side * int(6 * t) + ox, y + oy, t, h, side);
                else if (k % 2 && h % 100 < 30) tree(g, edge + side * int(8 * t) + ox, y + oy, t * 0.8f, h);
                else if (k % 4 == 1 && side > 0) {  // lampadaire
                    const int high = int(48 * t) + 3;
                    g.fillRect(edge + ox, y - high + oy, 1 + int(t * 2), high, DARK);
                    g.fillCircle(edge - int(6 * t) + ox, y - high + oy, 1 + int(2 * t), LIT);
                }
            } else if (place == COUNTRY) {
                bool crossing = false;
                const int j = int((k * spacing) / JUNCTION);
                if (junctionSide(j) == side && fabsf(k * spacing - (j + 0.5f) * JUNCTION - 8) < 18) crossing = true;
                if (!crossing && h % 100 < 60) tree(g, x + side * int(10 * t) + ox, y + oy, t, h);
            } else {
                // bornes au bord des routes, glissieres sur l'autoroute
                const int high = 1 + int(9 * t);
                g.fillRect(edge + ox, y - high + oy, 1 + int(2 * t), high, place == HIGHWAY ? GREY : LINE);
                if (place == HIGHWAY) {
                    const float t2 = depth(z + spacing);
                    const int y2 = road.y(t2), edge2 = road.middle(t2) + side * (road.half(t2) + 3 + int(8 * t2));
                    g.drawWideLine(edge + ox, y - high + oy, edge2 + ox, y2 - 1 - int(9 * t2) + oy, 0.5f + t, GREY);
                } else if (k % 3 == 0 && h % 100 < 45) {
                    tree(g, edge + side * int(60 * t + h % 30) + ox, y + oy, t * 0.8f, h);
                }
            }
        }
    }
}

// Grands panneaux au-dessus de l'autoroute
template <class G, class L>
void gantry(G& g, L label, const View& v, const Road& road, int ox, int oy) {
    static const char* const LEFT[] = {"ROUEN", "LYON", "BORDEAUX", "LILLE", "NANTES", "DIJON"};
    static const char* const RIGHT[] = {"CAEN", "PARIS", "TOULOUSE", "REIMS", "RENNES", "BEAUNE"};
    const int k = int(v.travelled / GANTRY);
    const float z = (k + 1) * GANTRY - v.travelled;
    if (z > 260 || z > v.metres) return;
    const float t = depth(z, 45);
    const int base = road.y(depth(z)), middle = road.middle(t), half = road.half(t) + 4;
    const int w = 8 + int(66 * t), h = 4 + int(18 * t), top = HORIZON - 2 - int(16 * t) - h / 2;
    for (int side = -1; side <= 1; side += 2) {
        g.fillRect(middle + side * half - 1 + ox, top + oy, 2 + int(2 * t), base - top, GREY);
    }
    g.fillRect(middle - half + ox, top + oy, 2 * half, 2, GREY);
    const uint32_t name = hash(k) % 6;
    for (int side = -1; side <= 1; side += 2) {
        const int cx = middle + side * (w / 2 + 2);
        g.fillRect(cx - w / 2 + ox, top + 2 + oy, w, h, BLUE);
        g.drawRect(cx - w / 2 + ox, top + 2 + oy, w, h, WHITE_);
        const char* text = side < 0 ? LEFT[name] : RIGHT[name];
        if (w >= 52 && h >= 12) label(text, cx + ox, top + 2 + (h - 7) / 2 + oy, WHITE_);
        else g.fillRect(cx - w / 3 + ox, top + 2 + h / 2 + oy, w * 2 / 3, 1, WHITE_);
    }
}

// Ce qui approche au bord ou en travers de la route
template <class G, class L>
void events(G& g, L label, const View& v, const Road& road, int ox, int oy) {
    if (v.metres > 180 || v.tunnel) return;
    float t = depth(float(v.metres), 30);
    if (t > 0.62f) t = 0.62f;  // reste visible a cote des compteurs
    const int y = road.y(t), middle = road.middle(t), half = road.half(t);
    int size = 3 + int(18 * t);
    if (v.ahead == STOP && v.metres < 60 && size < 16) size = 16;  // assez grand pour lire "STOP"
    const int x = middle + half + size - 3;
    if (v.ahead == STOP) {
        g.fillRect(x - 1 + ox, y - 2 * size + oy, 3, 2 * size, GREY);
        stopSign(g, label, x + ox, y - 2 * size - 2 + oy, size);
        g.fillRect(middle + ox, y - 1 + oy, half, 1 + int(4 * t), WHITE_);  // ligne d'arret
    } else if (v.ahead == LIGHT) {
        const int r = 2 + int(4 * t);
        g.fillRect(x - 1 + ox, y - 2 * size + oy, 3, 2 * size, GREY);
        trafficLight(g, x + ox, y - 2 * size + oy, r, v.green);
        g.fillRect(middle + ox, y - 1 + oy, half, 1 + int(4 * t), WHITE_);
    } else if (v.ahead == TOLL) {
        const int top = y - 16 - int(56 * t);
        for (int i = 0; i <= 2; i++) g.fillRect(middle - half + i * half - 2 + ox, top + oy, 4 + int(3 * t), y - top, GREY);
        g.fillRect(middle - half - 6 + ox, top + oy, 2 * half + 12, 9 + int(8 * t), BLUE);
        if (t > 0.25f) label("PEAGE", middle + ox, top + 1 + int(4 * t) + oy, WHITE_);
    } else if (v.ahead == ROUNDABOUT) {
        g.fillRect(x - 1 + ox, y - 2 * size + oy, 3, 2 * size, GREY);
        g.fillCircle(x + ox, y - 2 * size + oy, size, BLUE);
        g.drawCircle(x + ox, y - 2 * size + oy, size / 2, WHITE_);
    }
}

// L'entree du tunnel, percee dans la colline
template <class G>
void portal(G& g, const View& v, const Road& road, int ox, int oy) {
    const float t = depth(float(v.metres), 25);
    const int y = road.y(t), middle = road.middle(t), r = road.half(t) + 4 + int(10 * t);
    g.fillEllipse(middle + ox, y + oy, r * 2 + 30, r + 12 + int(14 * t), 0x1A43);
    g.fillRect(ox, y + oy, 240, BOTTOM - y, GRASS);
    g.fillArc(middle + ox, y + oy, r + 3, 0, 180, 360, GREY);
    g.fillArc(middle + ox, y + oy, r, 0, 180, 360, BLACK_);
    for (int yy = y; yy < BOTTOM; yy += 2) {  // la route repasse devant
        const float u = float(yy - HORIZON) / (BOTTOM - HORIZON);
        g.fillRect(road.middle(u) - road.half(u) + ox, yy + oy, 2 * road.half(u), 2, ASPHALT);
        g.fillRect(road.middle(u) - road.half(u) + ox, yy + oy, 2, 2, LINE);
        g.fillRect(road.middle(u) + road.half(u) - 2 + ox, yy + oy, 2, 2, LINE);
    }
}

// L'interieur : des anneaux de voute qui arrivent, des neons, puis la sortie
template <class G>
void vault(G& g, const View& v, const Road& road, int ox, int oy) {
    g.fillRect(ox, 30 + oy, 240, BOTTOM - 30, WALL2);
    const float spacing = 9;
    const int first = int(v.travelled / spacing);
    for (int k = first; k < first + 18; k++) {  // du plus proche au plus loin
        const float z = k * spacing - v.travelled + 3;
        if (z < 0) continue;
        const float t = depth(z);
        g.fillArc(road.middle(t) + ox, road.y(t) + oy, int(road.half(t) * 1.3f) + 3, 0, 180, 360, k % 2 ? WALL1 : WALL2);
    }
    const float end = depth(v.metres < 160 ? float(v.metres) : 160.0f);
    const int ex = road.middle(end), ey = road.y(end), er = int(road.half(end) * 1.3f) + 2;
    const Stops out = skyStops(daylight(v.hour, v.yearDay, v.dst), v.weather);  // le ciel au bout
    g.fillArc(ex + ox, ey + oy, er, 0, 180, 360, v.metres < 160 ? pack(out.low) : BLACK_);
    if (v.metres < 160) g.drawArc(ex + ox, ey + oy, er + 1, er, 180, 360, LINE);
}

template <class G>
void lamps(G& g, const View& v, const Road& road, int ox, int oy) {
    const float spacing = 9;
    const int first = int(v.travelled / spacing);
    for (int k = first + 16; k >= first; k--) {
        const float z = k * spacing - v.travelled;
        if (z < 0 || z > v.metres) continue;
        const float t = depth(z);
        const int y = road.y(t), middle = road.middle(t), half = road.half(t);
        const int high = int(half * 1.1f);
        g.fillRect(middle - 1 - int(5 * t) + ox, y - high + oy, 2 + int(10 * t), 1 + int(3 * t), LIT);
        for (int side = -1; side <= 1; side += 2) {
            g.fillRect(middle + side * (half + 4) - 1 + ox, y - int(20 * t) - 1 + oy, 2 + int(2 * t), 1 + int(3 * t), v.accent);
        }
    }
}

template <class G>
void car(G& g, float x, float y, float dx, float dy, uint16_t color) {
    auto quad = [&](float ahead, float behind, float wide, uint16_t ink) {
        const int ax = int(lroundf(x + dx * ahead - dy * wide)), ay = int(lroundf(y + dy * ahead + dx * wide));
        const int bx = int(lroundf(x + dx * ahead + dy * wide)), by = int(lroundf(y + dy * ahead - dx * wide));
        const int cx = int(lroundf(x - dx * behind + dy * wide)), cy = int(lroundf(y - dy * behind - dx * wide));
        const int ex = int(lroundf(x - dx * behind - dy * wide)), ey = int(lroundf(y - dy * behind + dx * wide));
        g.fillTriangle(ax, ay, bx, by, cx, cy, ink);
        g.fillTriangle(ax, ay, cx, cy, ex, ey, ink);
    };
    quad(8, 8, 5, BLACK_);
    quad(7, 7, 4, color);
    quad(3, 0, 3, 0x2965);    // pare-brise
    quad(-4, 6, 3, 0x2965);   // lunette arriere
}

// Le rond-point vu de dessus : on entre en bas a gauche, on tourne en sens inverse des
// aiguilles d'une montre et on sort sur la 1re (bas droite), 2e ou 3e branche
template <class G, class L>
void roundabout(G& g, L label, const View& v, int ox, int oy) {
    constexpr float CX = 120, CY = 71, OUT = 31, IN = 16, LANE = 23.5f, ARM = 12, RAD = 0.0174533f;
    constexpr float ARMS[] = {150, 30, -30, -150};  // degres, "y" vers le bas
    const int exit = v.aheadValue < 1 ? 1 : v.aheadValue > 3 ? 3 : v.aheadValue;
    g.fillRect(ox, 30 + oy, 240, BOTTOM - 30, 0x22A3);
    auto band = [&](float angle, float from, float to, float wide, uint16_t ink) {
        const float ux = cosf(angle * RAD), uy = sinf(angle * RAD), px = -uy * wide, py = ux * wide;
        const int ax = int(CX + ux * from + px) + ox, ay = int(CY + uy * from + py) + oy;
        const int bx = int(CX + ux * from - px) + ox, by = int(CY + uy * from - py) + oy;
        const int cx = int(CX + ux * to - px) + ox, cy = int(CY + uy * to - py) + oy;
        const int ex = int(CX + ux * to + px) + ox, ey = int(CY + uy * to + py) + oy;
        g.fillTriangle(ax, ay, bx, by, cx, cy, ink);
        g.fillTriangle(ax, ay, cx, cy, ex, ey, ink);
    };
    for (float a : ARMS) band(a, 20, 150, ARM + 1, LINE);
    g.fillCircle(int(CX) + ox, int(CY) + oy, int(OUT) + 1, LINE);
    for (float a : ARMS) band(a, 20, 150, ARM, ASPHALT);
    g.fillCircle(int(CX) + ox, int(CY) + oy, int(OUT), ASPHALT);
    for (float a : ARMS) {  // axes des branches et lignes d'entree en pointilles
        const float ux = cosf(a * RAD), uy = sinf(a * RAD);
        for (float d = OUT + 6; d < 120; d += 10) band(a, d, d + 5, 0.8f, LINE);
        for (int d = -18; d <= 18; d += 9) {
            g.fillRect(int(CX + cosf((a + d) * RAD) * (OUT + 1)) + ox, int(CY + sinf((a + d) * RAD) * (OUT + 1)) + oy, 2, 2, WHITE_);
        }
    }
    g.fillCircle(int(CX) + ox, int(CY) + oy, int(IN), WHITE_);
    g.fillCircle(int(CX) + ox, int(CY) + oy, int(IN) - 2, 0x3C86);
    g.fillCircle(int(CX) + ox, int(CY) + oy, 8, LEAF2);
    g.fillCircle(int(CX) + ox, int(CY) + oy, 3, 0x9CF3);

    // Le trajet : la voie d'entree, l'anneau, la voie de sortie (on roule a droite)
    float px[48], py[48];
    int n = 0;
    {
        const float ux = cosf(ARMS[0] * RAD), uy = sinf(ARMS[0] * RAD);
        for (float d = 78; d >= 38; d -= 8) {
            px[n] = CX + ux * d + uy * 6;
            py[n++] = CY + uy * d - ux * 6;
        }
        const float from = ARMS[0] - 24, to = ARMS[exit] + 24;
        const int steps = int((from - to) / 12) + 1;
        for (int i = 0; i <= steps; i++) {
            const float a = (from + (to - from) * i / steps) * RAD;
            px[n] = CX + cosf(a) * LANE;
            py[n++] = CY + sinf(a) * LANE;
        }
        const float ex = cosf(ARMS[exit] * RAD), ey = sinf(ARMS[exit] * RAD);
        for (float d = 38; d <= 90 && n < 48; d += 8) {
            px[n] = CX + ex * d - ey * 6;
            py[n++] = CY + ey * d + ex * 6;
        }
    }
    float length = 0;
    for (int i = 1; i < n; i++) length += hypotf(px[i] - px[i - 1], py[i] - py[i - 1]);
    for (int i = 1; i < n; i++) g.fillRect(int(px[i]) + ox - 1, int(py[i]) + oy - 1, 2, 2, v.accent);

    const float progress = v.hold >= 0 ? 0.2f + 0.8f * v.hold / 1000.0f : 0.2f * (40 - v.metres) / 40.0f;
    float rest = length * (progress < 0 ? 0 : progress > 1 ? 1 : progress);
    float x = px[0], y = py[0], dx = 0.87f, dy = -0.5f;
    for (int i = 1; i < n; i++) {
        const float step = hypotf(px[i] - px[i - 1], py[i] - py[i - 1]);
        if (step < 0.01f) continue;
        dx = (px[i] - px[i - 1]) / step;
        dy = (py[i] - py[i - 1]) / step;
        const float part = rest < step ? rest : step;
        x = px[i - 1] + dx * part;
        y = py[i - 1] + dy * part;
        if ((rest -= part) <= 0) break;
    }
    car(g, x + ox, y + oy, dx, dy, v.accent);
    static const char* const EXITS[] = {"", "Exit 1", "Exit 2", "Exit 3"};
    label(EXITS[exit], 26 + ox, 38 + oy, WHITE_);
}

// Une autre voiture sur la voie de gauche : de face avec ses phares, ou de dos avec ses feux
template <class G>
void traffic(G& g, const View& v, const Road& road, int ox, int oy) {
    static const uint16_t PAINT[] = {0x8C71, 0xA945, 0x3B76};
    for (int pass = 0; pass < 2; pass++) {  // la plus lointaine d'abord
        for (int i = 0; i < 6; i++) {
            const float z = v.carAt[i];
            if (!v.car[i] || z < -1 || z > 90 || (pass == 0) != (z > 20)) continue;
            const float t = depth(z);
            const bool back = (v.car[i] & 3) == OVERTAKING, truck = v.car[i] & TRUCK;
            const int w = 4 + int(48 * t), h = 3 + int((truck ? 46 : 26) * t);
            const int cx = road.middle(t) - road.half(t) / 2 + ox, base = road.y(t) - 1 + oy;
            const uint16_t paint = PAINT[i % 3];
            g.fillRect(cx - w / 2 + 1, base - h / 6, w / 5 + 1, h / 6 + 1, BLACK_);  // roues
            g.fillRect(cx + w / 2 - w / 5 - 1, base - h / 6, w / 5 + 1, h / 6 + 1, BLACK_);
            if (truck) {
                g.fillRect(cx - w / 2, base - h, w, h - h / 8, 0xAD55);
                g.fillRect(cx - w / 2 + 2, base - h / 2, w - 4, h / 5, 0x2965);
            } else {
                g.fillRect(cx - w / 2, base - h * 3 / 5, w, h / 2, paint);
                g.fillTriangle(cx - w / 2 + 1, base - h * 3 / 5, cx - w / 3, base - h, cx - w / 3, base - h * 3 / 5, paint);
                g.fillTriangle(cx + w / 2 - 1, base - h * 3 / 5, cx + w / 3, base - h, cx + w / 3, base - h * 3 / 5, paint);
                g.fillRect(cx - w / 3, base - h, 2 * (w / 3) + 1, h * 2 / 5 + 1, paint);
                g.fillRect(cx - w / 3 + 1, base - h + 1 + int(t), 2 * (w / 3) - 1, h / 4, 0x2965);  // vitre
            }
            const int r = 1 + int(3 * t), ly = base - h * 2 / 5 + (truck ? h / 5 : 0);
            for (int side = -1; side <= 1; side += 2) {
                const int lx = cx + side * (w / 2 - r - 1);
                if (back) {
                    g.fillRect(lx - r, ly - r / 2, 2 * r + 1, r + 1, RED_);
                } else {
                    g.fillCircle(lx, ly, r, LIT);
                    if (r > 1) g.fillCircle(lx, ly, r / 2, WHITE_);
                }
            }
        }
    }
}

// Passages pietons : des bandes dans la longueur de la route, de temps en temps en ville
template <class G>
void crossings(G& g, const View& v, const Road& road, int ox, int oy) {
    constexpr float EVERY = 55, LONG = 4;
    const int first = int(v.travelled / EVERY);
    for (int k = first + 2; k >= first; k--) {
        const float z = k * EVERY + 20 - v.travelled;
        if (z < 0 || z > 90 || hash(k * 17 + 3) % 100 >= 70) continue;
        if ((z > v.metres ? v.next : v.context) != CITY) continue;
        const float t = depth(z), far = depth(z + LONG);
        const int y = road.y(t), top = road.y(far);
        for (int i = 0; i < 6; i++) {
            const float a = -0.86f + i * 0.30f, b = a + 0.17f;  // largeur de route : -1 a 1
            const int x0 = road.middle(t) + a * road.half(t), x1 = road.middle(t) + b * road.half(t);
            const int x2 = road.middle(far) + a * road.half(far), x3 = road.middle(far) + b * road.half(far);
            g.fillTriangle(x0 + ox, y + oy, x1 + ox, y + oy, x3 + ox, top + oy, WHITE_);
            g.fillTriangle(x0 + ox, y + oy, x3 + ox, top + oy, x2 + ox, top + oy, WHITE_);
        }
    }
}

}  // namespace view

// La scene entre les deux bandeaux (lignes 30 a 112)
template <class G, class L>
void drawView(G& g, L label, const View& v, int ox, int oy) {
    using namespace view;
    const Daylight day = daylight(v.hour, v.yearDay, v.dst);
    Shade<G> land{g, day, v.weather, v.accent, true}, cars{g, day, v.weather, v.accent, false};
    if (v.ahead == ROUNDABOUT && (v.hold >= 0 || v.metres < 40)) return roundabout(land, label, v, ox, oy);

    Road road{0};
    if (v.ahead == TURN && v.metres < 150) road.bend = (v.aheadLeft ? -1 : 1) * 110.0f * (150 - v.metres) / 150;

    if (v.tunnel) {
        vault(g, v, road, ox, oy);
    } else {
        sky(g, day, v.weather, ox, oy);
        land.fillRect(ox, HORIZON + oy, 240, BOTTOM - HORIZON, GRASS);
    }
    for (int y = HORIZON; y < BOTTOM; y += 2) {
        const float t = float(y - HORIZON) / (BOTTOM - HORIZON);
        const int middle = road.middle(t), half = road.half(t);
        if (v.tunnel) {
            g.fillRect(middle - half + ox, y + oy, 2 * half, 2, ASPHALT);
            g.fillRect(middle - half + ox, y + oy, 2, 2, LINE);
            g.fillRect(middle + half - 2 + ox, y + oy, 2, 2, LINE);
        } else {
            land.fillRect(middle - half + ox, y + oy, 2 * half, 2, ASPHALT);
            land.fillRect(middle - half + ox, y + oy, 2, 2, LINE);
            land.fillRect(middle + half - 2 + ox, y + oy, 2, 2, LINE);
        }
    }
    if (!v.tunnel && v.context == COUNTRY) junctions(land, v, road, ox, oy);

    // Pointilles du milieu
    const int first = int(v.travelled / 10);
    for (int k = first + 12; k >= first; k--) {
        const float z = k * 10 - v.travelled;
        if (z < -3) continue;
        const float t = depth(z), t2 = depth(z + 4);
        g.drawWideLine(road.middle(t) + ox, road.y(t) + oy, road.middle(t2) + ox, road.y(t2) + oy, 0.4f + 2.0f * t, LINE);
    }

    if (!v.tunnel) crossings(land, v, road, ox, oy);

    if (v.tunnel) {
        lamps(g, v, road, ox, oy);
    } else {
        const bool entering = v.ahead == TUNNEL && v.metres < 220;
        if (entering) portal(land, v, road, ox, oy);
        View shown = v;
        if (entering) shown.travelled = v.travelled;
        scenery(land, shown, road, ox, oy);
        if (v.context == COUNTRY) junctionSigns(g, v, road, ox, oy);
        if (v.context == HIGHWAY && !entering && v.ahead != TOLL) gantry(g, label, v, road, ox, oy);
        events(g, label, v, road, ox, oy);
        traffic(cars, v, road, ox, oy);
        if (v.weather == DRIZZLE || v.weather == STORM) {
            const int drops = v.weather == STORM ? 45 : 18;
            for (int i = 0; i < drops; i++) {
                const int x = (i * 53 + v.now / 40) % 240, y = 30 + (i * 29 + v.now / 6) % (BOTTOM - 36);
                // claires sur un ciel sombre, bleutees sur un ciel clair
                const uint16_t ink = v.weather == STORM ? 0xAE1B : day.light > 0.5f ? 0x5352 : 0x7C53;
                g.drawLine(x + ox, y + oy, x - 2 + ox, y + 5 + oy, ink);
            }
        }
    }
}

// Pictogramme de la prochaine manoeuvre, dans le bandeau du haut
template <class G, class L>
void drawManoeuvre(G& g, L label, const View& v, int x, int y) {
    const uint16_t ink = v.accent;
    switch (v.ahead) {
        case TURN: {
            const int way = v.aheadLeft ? -1 : 1;
            g.fillRect(x - way * 5 - 2, y - 4, 5, 14, ink);
            g.fillRect(way > 0 ? x - 7 : x - 3, y - 6, 11, 5, ink);
            g.fillTriangle(x + way * 12, y - 4, x + way * 3, y - 12, x + way * 3, y + 4, ink);
            break;
        }
        case ROUNDABOUT:
            g.drawCircle(x, y - 3, 7, ink);
            g.drawCircle(x, y - 3, 6, ink);
            g.fillRect(x - 2, y + 4, 4, 7, ink);
            g.fillTriangle(x + 12, y - 9, x + 3, y - 10, x + 8, y - 2, ink);
            break;
        case STOP:
            view::stopSign(g, label, x, y + 1, 16);
            break;
        case LIGHT:
            view::trafficLight(g, x, y, 3, v.green);
            break;
        case ARRIVAL:
            g.fillRect(x - 8, y - 11, 3, 23, ink);
            g.fillTriangle(x - 5, y - 11, x + 11, y - 6, x - 5, y, ink);
            break;
        case TUNNEL:
            g.fillArc(x, y + 3, 12, 8, 180, 360, ink);
            g.fillRect(x - 12, y + 3, 5, 8, ink);
            g.fillRect(x + 8, y + 3, 5, 8, ink);
            break;
        default:  // tout droit
            g.fillRect(x - 2, y - 3, 5, 14, ink);
            g.fillTriangle(x, y - 13, x - 8, y - 2, x + 8, y - 2, ink);
            break;
    }
}

}  // namespace car
