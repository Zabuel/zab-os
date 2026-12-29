// Le visage de l'assistant : deux yeux carres et une petite bouche, a la maniere
// des "robot eyes" d'Arduino. Les formes glissent d'une expression a l'autre :
// paupieres, taille des yeux et courbe de la bouche sont des valeurs continues.
// Ne depend pas d'Arduino : le meme code dessine les apercus sur le PC.
#pragma once

#include <math.h>
#include <stdint.h>

namespace face {

enum Emotion { NEUTRAL, JOY, SURPRISE, SAD, THINKING, FOCUS, SLEEPY };
enum State { IDLE, LISTENING, WAITING, SPEAKING };

constexpr int WIDTH = 240, HEIGHT = 102;

struct Pose {
    State state = IDLE;
    Emotion emotion = NEUTRAL;
    float blink = 0;             // 0 : yeux ouverts, 1 : fermes
    float lookX = 0, lookY = 0;  // regard, de -1 a 1
    float level = 0;             // voix entendue ou dite, de 0 a 1
    uint32_t ms = 0;
    float wink = 0;              // 1 : l'oeil droit seul se ferme
};

// Ce qui est dessine ; chaque valeur rejoint en douceur celle de l'expression
struct Shape {
    float width = 42, left = 42, right = 42;  // yeux
    float happy = 0;   // la joue remonte
    float sad = 0;     // le coin exterieur tombe
    float focus = 0;   // le coin interieur se fronce
    float lid = 0;     // la paupiere du haut descend
    float mouth = 26;  // largeur de la bouche
    float smile = 0;   // -1 : moue, 1 : sourire
    float open = 0;    // hauteur d'ouverture
};

inline Shape shapeFor(const Pose& p) {
    Shape s;
    switch (p.emotion) {
        case JOY: s.happy = 1; s.smile = 1; s.mouth = 34; break;
        case SURPRISE: s.width = s.left = s.right = 50; s.mouth = 20; s.open = 16; break;
        case SAD: s.sad = 1; s.left = s.right = 38; s.smile = -0.8f; s.mouth = 28; break;
        case THINKING: s.right = 28; s.lid = 0.12f; s.mouth = 16; break;
        case FOCUS: s.focus = 1; s.left = s.right = 36; s.mouth = 18; break;
        case SLEEPY: s.lid = 0.6f; s.mouth = 14; s.open = 3; break;
        default: break;
    }
    if (p.state == LISTENING) {  // attentif : les yeux grandissent avec la voix
        s.left += 4 + p.level * 10;
        s.right += 4 + p.level * 10;
        s.mouth = 16;
    }
    return s;
}

inline void ease(Shape& s, const Shape& to, float step) {
    float* a = &s.width;
    const float* b = &to.width;
    for (int i = 0; i < int(sizeof(Shape) / sizeof(float)); i++) a[i] += (b[i] - a[i]) * step;
}

template <class G>
void eye(G& g, int cx, int cy, int w, int h, const Shape& s, bool left, uint16_t ink, uint16_t paper) {
    const int x = cx - w / 2, y = cy - h / 2;
    const int r = h > 16 ? 8 : h / 2;
    g.fillRoundRect(x, y, w, h, r, ink);
    if (h < 12) return;  // paupieres presque fermees : un trait suffit
    const int inner = left ? x + w : x, outer = left ? x : x + w;
    const int top = y - 1;
    if (s.lid > 0.02f) g.fillRect(x, top, w, int(s.lid * h) + 1, paper);
    if (s.sad > 0.02f) g.fillTriangle(outer, top, inner, top, outer, top + int(s.sad * h * 0.55f), paper);
    if (s.focus > 0.02f) g.fillTriangle(outer, top, inner, top, inner, top + int(s.focus * h * 0.3f), paper);
    if (s.happy > 0.02f) {
        const int radius = w * 2 / 3;
        g.fillCircle(cx, y + h + 1 + radius - int(s.happy * h * 0.46f), radius, paper);
    }
}

// La bouche, colonne par colonne : droite, sourire, moue ou ouverte, sans saut
template <class G>
void lips(G& g, int cx, int cy, const Shape& s, uint16_t ink, uint16_t paper) {
    const int half = int(s.mouth / 2);
    if (half < 2) return;
    for (int i = -half; i <= half; i++) {
        const float u = float(i) / half, bowl = 1 - u * u;
        const float round = sqrtf(bowl > 0 ? bowl : 0);
        const int y = cy + int(s.smile * 11 * (bowl - 0.5f));
        const int gap = int(s.open * round);
        const int thick = abs(i) == half ? 3 : 5;
        g.fillRect(cx + i, y - gap / 2, 1, gap + thick, ink);
    }
}

template <class G>
void draw(G& g, const Pose& p, const Shape& s, uint16_t ink, uint16_t paper) {
    g.fillRect(0, 0, WIDTH, HEIGHT, paper);

    const float open = 1 - p.blink;
    int left = int(s.left * open), right = int(s.right * open * (1 - p.wink));
    if (left < 4) left = 4;
    if (right < 4) right = 4;
    const int dx = int(p.lookX * 14), dy = int(p.lookY * 8);
    // Il respire : un pixel de haut en bas
    const int bob = p.state == IDLE && (p.ms / 1600) % 2 ? 1 : 0;
    // En regardant de cote, l'oeil de ce cote grandit un peu
    const int more = int(p.lookX * 4);
    eye(g, 72 + dx, 36 + dy + bob, int(s.width) - more, left, s, true, ink, paper);
    eye(g, 168 + dx, 36 + dy + bob, int(s.width) + more, right, s, false, ink, paper);

    const int mx = 120 + dx / 2, my = 80 + dy / 3 + bob;
    if (p.state == WAITING) {
        for (int i = 0; i < 3; i++) {
            const int up = int((p.ms / 220) % 3) == i ? 4 : 0;
            g.fillRect(mx - 16 + i * 13, my - up, 6, 6, ink);
        }
    } else if (p.state == SPEAKING) {  // la bouche suit la voix
        Shape voice = s;
        voice.open = s.open * 0.3f + p.level * 20;
        voice.mouth = s.mouth + 4 - p.level * 8;
        voice.smile = s.smile * 0.6f;
        lips(g, mx, my, voice, ink, paper);
    } else {
        lips(g, mx, my, s, ink, paper);
    }
}

}  // namespace face
