// Casse-briques, duel de reflexes et pluie de mots.
#include <math.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <memory>

#include "apps.h"
#include "config.h"
#include "game.h"
#include "pixelfont.h"
#include "player.h"
#include "widgets.h"

using namespace Game;

namespace {

// Sans accents ni lettres absentes du clavier
const char* const WORDS_EN[] = {
    "cat", "dog", "moon", "sun", "apple", "pear", "train", "plane", "boat", "house", "garden", "flower", "tree",
    "cloud", "rain", "snow", "wind", "storm", "book", "pen", "table", "chair", "door", "rocket", "robot",
    "pirate", "dragon", "castle", "forest", "river", "mountain", "beach", "sand", "wave", "fish", "turtle",
    "rabbit", "fox", "owl", "bee", "berry", "banana", "lemon", "cake", "candy", "music", "guitar", "piano",
    "drum", "ball", "bike", "truck", "road", "bridge", "tunnel", "star", "planet", "comet", "galaxy", "screen",
    "keyboard", "mouse", "cable", "pixel", "code", "box", "key", "bag", "king", "queen", "tiger", "lion",
    "monkey", "zebra", "giraffe", "panda", "koala",
};
const char* const WORDS_FR[] = {
    "chat", "chien", "lune", "soleil", "pomme", "poire", "train", "avion", "bateau", "maison", "jardin", "fleur",
    "arbre", "nuage", "pluie", "neige", "vent", "orage", "livre", "stylo", "table", "chaise", "porte", "fusee",
    "robot", "pirate", "dragon", "chateau", "foret", "riviere", "montagne", "plage", "sable", "vague", "poisson",
    "tortue", "lapin", "renard", "hibou", "abeille", "fraise", "banane", "citron", "gateau", "bonbon", "musique",
    "guitare", "piano", "tambour", "ballon", "velo", "moto", "camion", "route", "pont", "tunnel", "etoile",
    "planete", "comete", "galaxie", "ecran", "clavier", "souris", "cable", "pixel", "code", "boite", "clef",
    "sac", "roi", "reine", "tigre", "lion", "singe", "zebre", "girafe", "panda", "koala",
};
const char* const WORDS_ES[] = {
    "gato", "perro", "luna", "sol", "manzana", "pera", "tren", "barco", "casa", "flor", "nube", "lluvia", "nieve",
    "viento", "tormenta", "libro", "pluma", "mesa", "silla", "puerta", "cohete", "robot", "pirata", "castillo",
    "bosque", "rio", "playa", "arena", "ola", "pez", "tortuga", "conejo", "zorro", "abeja", "fresa", "banana",
    "pastel", "dulce", "musica", "guitarra", "piano", "tambor", "pelota", "bici", "moto", "camion", "ruta",
    "puente", "tunel", "estrella", "planeta", "cometa", "galaxia", "pantalla", "teclado", "cable", "pixel",
    "codigo", "caja", "llave", "bolsa", "rey", "reina", "tigre", "mono", "cebra", "jirafa", "panda", "koala",
    "vaca", "pato", "cerdo", "queso", "leche", "pan", "huevo", "mar", "isla",
};
const char* const WORDS_DE[] = {
    "katze", "hund", "mond", "sonne", "apfel", "birne", "zug", "flugzeug", "boot", "haus", "garten", "blume",
    "baum", "wolke", "regen", "schnee", "wind", "sturm", "buch", "stift", "tisch", "stuhl", "rakete", "roboter",
    "pirat", "drache", "burg", "wald", "fluss", "berg", "strand", "sand", "welle", "fisch", "hase", "fuchs",
    "eule", "biene", "banane", "zitrone", "kuchen", "bonbon", "musik", "gitarre", "klavier", "trommel", "ball",
    "fahrrad", "laster", "weg", "tunnel", "stern", "planet", "komet", "galaxie", "bild", "tastatur", "maus",
    "kabel", "pixel", "code", "kiste", "sack", "reis", "turm", "tiger", "affe", "zebra", "giraffe", "panda",
    "koala", "kuh", "ente", "schwein", "milch", "brot", "ei", "meer", "insel",
};
// Japonais : en romaji, le clavier ne tape pas les kana
const char* const WORDS_JA[] = {
    "neko", "inu", "sakura", "yama", "kawa", "sora", "umi", "hana", "tsuki", "hoshi",
    "ame", "yuki", "kaze", "mori", "tori", "sakana", "uma", "kuma", "saru", "kitsune",
    "kaeru", "kame", "ringo", "mikan", "momo", "budou", "ichigo", "gohan", "sushi", "ocha",
    "mizu", "pan", "tamago", "niku", "yasai", "hon", "kami", "pen", "tsukue", "isu",
    "mado", "doa", "ie", "heya", "niwa", "michi", "eki", "densha", "kuruma", "fune",
    "hikouki", "gakkou", "sensei", "tomodachi", "kazoku", "chichi", "haha", "ani", "ane", "asa",
    "hiru", "yoru", "haru", "natsu", "aki", "fuyu", "aka", "ao", "shiro", "kuro",
    "midori"};
// Dans l'ordre de I18n::Lang
const struct {
    const char* const* words;
    int count;
} WORD_LISTS[] = {{WORDS_EN, sizeof(WORDS_EN) / sizeof(char*)}, {WORDS_FR, sizeof(WORDS_FR) / sizeof(char*)},
                  {WORDS_ES, sizeof(WORDS_ES) / sizeof(char*)}, {WORDS_DE, sizeof(WORDS_DE) / sizeof(char*)},
                  {WORDS_JA, sizeof(WORDS_JA) / sizeof(char*)}};
static_assert(sizeof(WORD_LISTS) / sizeof(WORD_LISTS[0]) == I18n::COUNT, "une liste de mots par langue");

float unit() { return esp_random() / 4294967295.0f; }

// ---------------------------------------------------------------- eclats

struct Spark {
    float x, y, vx, vy, life;
    uint8_t ink;
};

template <int COUNT>
struct Sparks {
    Spark all[COUNT] = {};
    int next = 0;
    void burst(float x, float y, uint8_t ink, int count, float force = 60) {
        for (int i = 0; i < count; i++) {
            Spark& s = all[next = (next + 1) % COUNT];
            const float a = unit() * TWO_PI, v = force * (0.3f + unit());
            s = {x, y, v * cosf(a), v * sinf(a) - 20, 0.3f + unit() * 0.4f, ink};
        }
    }
    void draw(Canvas& g, float dt) {
        for (Spark& s : all) {
            if (s.life <= 0) continue;
            s.life -= dt;
            s.vy += 160 * dt;
            s.x += s.vx * dt;
            s.y += s.vy * dt;
            const int size = s.life > 0.25f ? 3 : 2;
            g.fillRect(s.x, s.y, size, size, s.ink);
        }
    }
};

// Un dessin en gros pixels ; "flip" le retourne, "lying" le couche
void art(Canvas& g, const char* const* rows, int count, int x, int y, int size, uint8_t shirt, bool flip, bool lying = false) {
    const int wide = strlen(rows[0]);
    for (int r = 0; r < count; r++) {
        for (int c = 0; c < wide; c++) {
            const char dot = rows[r][c];
            if (dot == '.') continue;
            const uint8_t ink = dot == 't' ? shirt : dot == 's' ? SKIN : dot == 'w' ? LIGHT : dot == 'o' ? WOOD
                                : dot == 'p' ? JEANS : dot == 'y' ? SUN : dot == 'g' ? GREY : dot == 'r' ? BAD : BACK;
            const int col = flip ? wide - 1 - c : c;
            if (lying) g.fillRect(x + (flip ? r : count - 1 - r) * size, y + c * size, size, size, ink);
            else g.fillRect(x + col * size, y + r * size, size, size, ink);
        }
    }
}

// Choix d'un niveau : haut / bas, Entree ; -1 si on part
int chooseLevel(Canvas& g, const char* title, int selected) {
    static const char* const NAMES[] = {N_("Easy"), N_("Medium"), N_("Hard")};
    static const uint8_t INKS[] = {GOOD, SUN, BAD};
    for (;;) {
        g.fillScreen(BACK);
        Pixels::centred(g, title, 8, 3, THEME);
        for (int i = 0; i < 3; i++) {
            const int y = 44 + i * 30;
            g.fillRoundRect(50, y, 140, 24, 4, i == selected ? INKS[i] : GREY);
            g.fillRoundRect(52, y + 2, 136, 20, 3, i == selected ? INKS[i] : BACK);
            g.setTextColor(i == selected ? BACK : LIGHT);
            g.drawCentreString(tr(NAMES[i]), 120, y + 4);
        }
        g.show();
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys)) return -1;
        if (keys.enter) return selected;
        for (char c : keys.word) {
            if (c == ';') selected = (selected + 2) % 3;
            else if (c == '.') selected = (selected + 1) % 3;
        }
        delay(15);
    }
}

// ---------------------------------------------------------------- casse-briques

constexpr int COLS = 10, ROWS = 7, BRICK_W = 24, BRICK_H = 8, BRICK_TOP = 13, PADDLE = 40, PADDLE_Y = 126;
constexpr int BALLS = 3, SHOTS = 10, DROPS = 4, LEVELS = 10;

// '1' : une brique ; '2' : il faut la toucher deux fois
const char* const PATTERNS[LEVELS][ROWS] = {
    {"..........", "1111111111", "1111111111", "1111111111", "..........", "..........", ".........."},
    {"....11....", "...1111...", "..111111..", ".11111111.", "1111111111", "..........", ".........."},
    {"1.1.1.1.1.", ".1.1.1.1.1", "1.1.1.1.1.", ".1.1.1.1.1", "1.1.1.1.1.", ".1.1.1.1.1", ".........."},
    {"2222222222", "1........1", "1.111111.1", "1.1....1.1", "1.111111.1", "1........1", "2222222222"},
    {"11..22..11", "11..22..11", "11..22..11", "11..22..11", "11..22..11", "..........", ".........."},
    {".11....11.", "1111..1111", "1221111221", ".11111111.", "..111111..", "...1111...", "....11...."},
    {"....22....", "...2112...", "..211112..", ".21111112.", "..211112..", "...2112...", "....22...."},
    {"1111111111", "..........", "2222222222", "..........", "1111111111", "..........", "2222222222"},
    {"2.111111.2", "2.1....1.2", "2.1.22.1.2", "2.1.22.1.2", "2.1....1.2", "2.111111.2", "2........2"},
    {"2222222222", "2111111112", "2122222212", "2121111212", "2122222212", "2111111112", "2222222222"},
};

enum Bonus : uint8_t { NO_BONUS, GLUE, GUN, INVERT, MULTI };

struct Ball {
    bool on, stuck;
    float x, y, vx, vy, offset;
};
struct Drop {
    uint8_t kind;
    float x, y;
};
struct Shot {
    bool on;
    float x, y;
};

struct Bricks {
    uint8_t brick[ROWS][COLS];
    Ball balls[BALLS];
    Drop drops[DROPS];
    Shot shots[SHOTS];
    Sparks<90> sparks;
    int level = 1, score = 0, lives = 3, left = 0, ammo = 0;
    float pad = 100, timer = 0;  // "timer" : secondes restantes de glue ou d'inversion
    uint8_t power = NO_BONUS;
    bool serve = true;  // la balle attend le service (une balle collee, elle, n'attend qu'Entree)

    void reset() {  // une balle sur la raquette, sans bonus
        for (Ball& b : balls) b.on = false;
        for (Drop& d : drops) d.kind = NO_BONUS;
        for (Shot& s : shots) s.on = false;
        power = NO_BONUS;
        ammo = 0;
        serve = true;
        balls[0] = {true, true, pad + PADDLE / 2, PADDLE_Y - 4.0f, 0, 0, PADDLE / 2};
    }
    void newGame() {
        level = 1;
        score = 0;
        lives = 3;
        pad = 100;
        for (Spark& s : sparks.all) s.life = 0;
        build();
    }
    void build() {
        left = 0;
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                const char dot = PATTERNS[level - 1][r][c];
                brick[r][c] = dot == '.' ? 0 : dot - '0';
                left += brick[r][c] ? 1 : 0;
            }
        }
        reset();
    }
    void launch(Ball& b) {
        b.stuck = false;
        serve = false;
        b.vx = (b.offset - PADDLE / 2) * 5 + (unit() < 0.5f ? -12 : 12);
        b.vy = -(95 + level * 7);
        beep(700, 20);
    }
    // Vrai s'il y avait une brique a cet endroit
    bool hit(float x, float y) {
        const int c = int(x) / BRICK_W, r = (int(y) - BRICK_TOP) / BRICK_H;
        if (y < BRICK_TOP || x < 0 || c >= COLS || r >= ROWS || !brick[r][c]) return false;
        const float cx = c * BRICK_W + BRICK_W / 2, cy = BRICK_TOP + r * BRICK_H + BRICK_H / 2;
        score += 10;
        if (--brick[r][c]) {  // fendue
            sparks.burst(cx, cy, LIGHT, 4, 35);
            beep(500, 25);
            return true;
        }
        left--;
        sparks.burst(cx, cy, inkOf(r, 1), 12);
        beep(900 + r * 120, 25);
        if (esp_random() % 100 < 18) {
            for (Drop& d : drops) {
                if (d.kind) continue;
                d = {uint8_t(1 + esp_random() % 4), cx, cy};
                break;
            }
        }
        return true;
    }
    static uint8_t inkOf(int row, int strength) {
        static const uint8_t INKS[ROWS] = {BAD, THEME, SUN, GOOD, SKY, SKIN, JEANS};
        return strength > 1 ? GREY : INKS[row];
    }
    void take(uint8_t kind) {
        beep(1600, 90);
        sparks.burst(pad + PADDLE / 2, PADDLE_Y, SUN, 14);
        if (kind == MULTI) {
            const Ball* from = nullptr;
            for (const Ball& b : balls) {
                if (b.on) from = &b;
            }
            const float x = from ? from->x : pad + PADDLE / 2, y = from ? from->y : PADDLE_Y - 4;
            for (Ball& b : balls) {
                if (b.on) continue;
                const float a = -0.3f - unit() * 2.5f, v = 100 + level * 7;
                b = {true, false, x, y, v * cosf(a), v * sinf(a), 0};
            }
            return;
        }
        power = kind;
        timer = kind == GLUE ? 20 : 10;
        ammo = kind == GUN ? SHOTS : 0;
    }
    // "move" : -1 a 1 ; "fire" : l'appui sur Entree (ou la touche du service)
    void step(float dt, float move, bool fire) {
        if (power == INVERT) move = -move;
        pad = constrain(pad + move * 210 * dt, 0.0f, 240.0f - PADDLE);
        if ((power == GLUE || power == INVERT) && (timer -= dt) <= 0) {
            power = NO_BONUS;  // une balle encore collee le reste, jusqu'a Entree
        }
        bool released = false;
        if (fire) {
            for (Ball& b : balls) {
                if (b.on && b.stuck) {
                    launch(b);
                    released = true;
                }
            }
        }
        if (fire && !released && power == GUN && ammo > 0) {
            for (Shot& s : shots) {
                if (s.on) continue;
                s = {true, pad + (ammo % 2 ? 4 : PADDLE - 4), PADDLE_Y - 2.0f};
                ammo--;
                beep(2200, 15);
                break;
            }
        }
        if (power == GUN && !ammo) power = NO_BONUS;
        for (Shot& s : shots) {
            if (!s.on) continue;
            s.y -= 230 * dt;
            if (hit(s.x, s.y) || s.y < 10) s.on = false;
        }
        for (Ball& b : balls) {
            if (!b.on) continue;
            if (b.stuck) {
                b.x = pad + b.offset;
                b.y = PADDLE_Y - 4;
                continue;
            }
            b.x += b.vx * dt;
            b.y += b.vy * dt;
            if (b.x < 2 || b.x > 237) {
                b.vx = -b.vx;
                b.x = constrain(b.x, 2.0f, 237.0f);
            }
            if (b.y < 12) b.vy = fabsf(b.vy);
            if (b.vy > 0 && b.y >= PADDLE_Y - 3 && b.y < PADDLE_Y + 3 && b.x >= pad - 3 && b.x <= pad + PADDLE + 3) {
                if (power == GLUE) {
                    b.stuck = true;
                    b.offset = constrain(b.x - pad, 2.0f, PADDLE - 2.0f);
                } else {
                    b.vy = -fabsf(b.vy);
                    b.vx = (b.x - pad - PADDLE / 2) * 6;  // l'angle depend de l'endroit touche
                }
                beep(600, 20);
            }
            if (hit(b.x, b.y)) {  // elle ressort avant de repartir : une brique double ne casse pas d'un coup
                b.x -= b.vx * dt;
                b.y -= b.vy * dt;
                b.vy = -b.vy;
            }
            if (b.y > 137) b.on = false;
        }
        for (Drop& d : drops) {
            if (!d.kind) continue;
            d.y += 42 * dt;
            if (d.y >= PADDLE_Y - 5 && d.y < PADDLE_Y + 5 && d.x > pad - 8 && d.x < pad + PADDLE + 8) {
                take(d.kind);
                d.kind = NO_BONUS;
            } else if (d.y > 137) {
                d.kind = NO_BONUS;
            }
        }
    }
    void draw(Canvas& g, float dt) {
        static const char LETTERS[] = " GMIB";
        static const uint8_t COLORS[] = {BACK, GOOD, SUN, BAD, SKY};
        static const char* const NAMES[] = {"", N_("Glue"), N_("Gun"), N_("Inverted !"), ""};
        g.fillScreen(BACK);
        g.setTextColor(LIGHT);
        g.drawString(String(score), 2, -2);
        g.drawCentreString(String(tr("Level")) + " " + String(level), 120, -2);
        for (int i = 0; i < lives; i++) g.fillCircle(234 - i * 9, 5, 3, SUN);
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                if (!brick[r][c]) continue;
                const int x = c * BRICK_W, y = BRICK_TOP + r * BRICK_H;
                g.fillRect(x + 1, y + 1, BRICK_W - 2, BRICK_H - 1, inkOf(r, brick[r][c]));
                g.fillRect(x + 1, y + 1, BRICK_W - 4, 2, LIGHT);  // reflet
                g.fillRect(x + 3, y + BRICK_H - 1, BRICK_W - 4, 1, GREY);
                if (brick[r][c] > 1) g.fillRect(x + 10, y + 4, 4, 2, BACK);
            }
        }
        sparks.draw(g, dt);
        for (const Drop& d : drops) {
            if (!d.kind) continue;
            g.fillRoundRect(d.x - 7, d.y - 6, 15, 13, 4, COLORS[d.kind]);
            Pixels::letter(g, LETTERS[d.kind], d.x - 2, d.y - 3, 1, BACK);
        }
        for (const Shot& s : shots) {
            if (s.on) g.fillRect(s.x - 1, s.y - 5, 3, 6, SUN);
        }
        const uint8_t body = power == GLUE ? GOOD : power == INVERT ? BAD : THEME;
        g.fillRect(pad + 2, PADDLE_Y, PADDLE - 4, 6, body);
        g.fillRect(pad, PADDLE_Y + 1, 4, 4, LIGHT);
        g.fillRect(pad + PADDLE - 4, PADDLE_Y + 1, 4, 4, LIGHT);
        g.fillRect(pad + 4, PADDLE_Y + 1, PADDLE - 8, 1, LIGHT);
        if (power == GUN) {
            g.fillRect(pad + 3, PADDLE_Y - 4, 3, 4, LIGHT);
            g.fillRect(pad + PADDLE - 6, PADDLE_Y - 4, 3, 4, LIGHT);
        }
        for (const Ball& b : balls) {
            if (!b.on) continue;
            g.fillRect(b.x - 2, b.y - 1, 5, 3, SUN);
            g.fillRect(b.x - 1, b.y - 2, 3, 5, SUN);
        }
        if (power) {
            g.setTextColor(COLORS[power]);
            g.drawCentreString(String(tr(NAMES[power])) + " " + String(power == GUN ? ammo : int(timer) + 1), 120, 96);
        }
    }
};

// ---------------------------------------------------------------- duel

const char* const COWBOY[] = {
    "...oooo.....", "...oooo.....", ".oooooooo...", "...ssss.....", "...sksk.....", "...ssss.....", "..tttttt....",
    ".stttttts...", ".s.tttt.sgg.", ".s.tttt..g..", "...yyyy.....", "...pppp.....", "...p..p.....", "...p..p.....",
    "...p..p.....", "..oo..oo....",
};
constexpr int COWBOY_ROWS = 16;

// La scene : un coucher de soleil, les deux duellistes et le score en etoiles
// "shot" : le gagnant (0 gauche, 1 droite, -1 personne)
void duelScene(Canvas& g, const int* points, int shot, const char* word, uint8_t ink, int frame) {
    g.fillScreen(BACK);
    g.fillRect(0, 62, 240, 24, JEANS);
    g.fillRect(0, 86, 240, 22, BAD);
    g.fillCircle(120, 104, 24, SUN);
    g.fillRect(0, 108, 240, 27, WOOD);
    g.fillRect(0, 108, 240, 2, SKIN);
    for (int x : {62, 176}) {  // deux cactus
        g.fillRect(x, 90, 5, 20, GOOD);
        g.fillRect(x - 6, 95, 3, 8, GOOD);
        g.fillRect(x - 6, 101, 8, 3, GOOD);
        g.fillRect(x + 8, 92, 3, 8, GOOD);
        g.fillRect(x + 4, 98, 7, 3, GOOD);
    }
    for (int player = 0; player < 2; player++) {
        const bool down = shot >= 0 && shot != player;
        const int x = player ? 196 : 8;
        if (down) art(g, COWBOY, COWBOY_ROWS, player ? 180 : 4, 82, 3, player ? SKY : THEME, player, true);
        else art(g, COWBOY, COWBOY_ROWS, x, 66, 3, player ? SKY : THEME, player);
        for (int i = 0; i < 5; i++) {
            const int sx = player ? 232 - i * 12 : 8 + i * 12;
            g.fillRect(sx - 1, 4, 3, 9, i < points[player] ? SUN : GREY);
            g.fillRect(sx - 4, 7, 9, 3, i < points[player] ? SUN : GREY);
        }
    }
    if (shot >= 0 && frame < 6) {  // l'eclair du coup de feu et la balle
        const int from = shot ? 196 : 40, way = shot ? -1 : 1;
        g.fillTriangle(from, 92, from + way * (10 + frame * 3), 86, from + way * (10 + frame * 3), 98, SUN);
        g.fillRect(from + way * frame * 28, 91, 6, 3, LIGHT);
    }
    g.setTextColor(LIGHT);
    g.drawString("Ctrl", 6, 117);
    g.drawRightString(tr("Space"), 234, 117);
    Pixels::centred(g, word, 26, strlen(word) > 6 ? 3 : 5, ink);
}

// Le coup de feu : un claquement sec, puis une detonation grave qui roule
struct Gunshot {
    static constexpr int SIZE = 5000, RATE = 11025, CHANNEL = 1;
    std::unique_ptr<int16_t[]> samples{new (std::nothrow) int16_t[SIZE]};
    Gunshot() {
        if (!samples) return;
        float low = 0, low2 = 0;
        for (int i = 0; i < SIZE; i++) {
            const float noise = int(esp_random() % 2001) - 1000;
            low += 0.12f * (noise - low);
            low2 += 0.12f * (low - low2);
            const float crack = noise * 30 * expf(-i / 110.0f), boom = low2 * 150 * expf(-i / 1100.0f);
            samples[i] = int16_t(constrain(crack + boom, -30000.0f, 30000.0f));
        }
    }
    void fire() {
        if (samples) M5Cardputer.Speaker.playRaw(samples.get(), SIZE, RATE, false, 1, CHANNEL, true);
    }
    ~Gunshot() {  // le son ne doit plus lire le tampon quand il est rendu
        M5Cardputer.Speaker.stop(CHANNEL);
        while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
    }
};

}  // namespace

void runBricks() {
    Widgets::openApp();
    Canvas g;
    std::unique_ptr<Bricks> memory(new (std::nothrow) Bricks);
    if (!g.ok || !memory) return noMemory("Brick Breaker");
    static const char* const RULES[] = {"Ctrl or Left : go left", "Space or Right : go right", "10 levels, 3 balls.",
                                        "Bonus : G glue, M gun,", "I inverted, B many balls.", "Enter : shoot or release"};
    if (!intro("BRICK BREAKER", RULES, 6)) return;
    Bricks& game = *memory;
    for (;;) {
        game.newGame();
        float zx = 0, zy = 0;
        bool wasKeys = true;  // une touche deja enfoncee ne lance rien
        uint32_t last = micros();
        slope(zx, zy);
        bool won = false;
        while (game.lives && !won) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (leaving(keys)) return;
            if (help(keys)) last = micros();
            const float dt = min(0.03f, (micros() - last) / 1e6f);
            last = micros();
            auto& keyboard = M5Cardputer.Keyboard;
            const bool space = keyboard.keysState().space;
            const bool toLeft = keyboard.keysState().ctrl || keyboard.isKeyPressed(',');
            const bool toRight = space || keyboard.isKeyPressed('/');
            float move = int(toRight) - int(toLeft);
            const bool any = toLeft || toRight || space;
            float sx = zx, sy = zy;
            slope(sx, sy);
            const float lean = sx - zx;
            if (!toLeft && !toRight && fabsf(lean) > 5) move = constrain((lean - copysignf(5, lean)) / 14, -1.0f, 1.0f);
            bool fire = keys.enter;  // seule Entree relance une balle collee et tire
            // le service : la premiere touche lance
            if (game.serve && any && !wasKeys) fire = true;
            wasKeys = any;
            game.step(dt, move, fire);
            bool alive = false;
            for (const Ball& b : game.balls) alive = alive || b.on;
            if (!alive) {
                beep(180, 300);
                if (--game.lives) game.reset();
            }
            game.draw(g, dt);
            g.show();
            if (!game.left && game.lives) {
                Pixels::centred(g, "BRAVO!", 90, 3, SUN);
                g.show();
                beep(1800, 250);
                if (!wait(1200)) return;
                if (game.level == LEVELS) won = true;
                else {
                    game.level++;
                    game.build();
                    last = micros();
                }
            }
            delay(5);
        }
        if (!again(won ? N_("You win !") : N_("Game over"), String(tr("Score")) + " : " + String(game.score),
                   String(tr("Best")) + " : " + String(best("brickBest", game.score)))) {
            return;
        }
    }
}

void runReflexDuel() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Reflex Duel");
    static const char* const RULES[] = {"Two players, one key each :", "Left : Ctrl    Right : Space",
                                        "Press first when GO appears.", "Too early : point for the other.",
                                        "5 points win."};
    if (!intro("REFLEX DUEL", RULES, 5)) return;
    Gunshot gun;
    for (;;) {
        int points[2] = {0, 0};
        while (points[0] < 5 && points[1] < 5) {
            duelScene(g, points, -1, "...", LIGHT, 0);
            g.show();
            // Les deux touches doivent etre lachees avant de repartir
            do {
                if (leaving(CardputerWifi::readKeys())) return;
                delay(10);
            } while (M5Cardputer.Keyboard.keysState().ctrl || M5Cardputer.Keyboard.keysState().space);
            const uint32_t start = millis(), go = 1500 + esp_random() % 3500;
            bool shown = false, early = false;
            int winner = -1;
            while (winner < 0) {
                if (leaving(CardputerWifi::readKeys())) return;
                const bool a = M5Cardputer.Keyboard.keysState().ctrl, b = M5Cardputer.Keyboard.keysState().space;
                if (!shown && millis() - start >= go) {
                    shown = true;
                    duelScene(g, points, -1, "GO!", GOOD, 0);
                    g.show();
                    beep(1900, 120);
                }
                if (a != b) {
                    early = !shown;
                    winner = a != early ? 0 : 1;  // trop tot : le point va a l'autre
                } else if (a && b) {
                    break;  // ensemble : on rejoue la manche
                }
                delay(1);
            }
            if (winner < 0) {
                duelScene(g, points, -1, "=", SUN, 0);
                g.show();
            } else {
                points[winner]++;
                gun.fire();
                for (int frame = 0; frame < 8; frame++) {
                    duelScene(g, points, winner, early ? "FAIL!" : "BANG!", early ? BAD : SUN, frame);
                    g.show();
                    delay(40);
                }
            }
            if (!wait(1200)) return;
        }
        if (!again(points[1] >= 5 ? N_("Space wins !") : N_("Ctrl wins !"),
                   String(points[0]) + "  -  " + String(points[1]))) {
            return;
        }
    }
}

void runWordRain() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Word Rain");
    static const char* const RULES[] = {"Words are falling.", "Type them before they land.",
                                        "Del : Erase a letter", "Esc : Quit        3 lives."};
    if (!intro("WORD RAIN", RULES, 4)) return;
    // Les records suivent leur vitesse : l'ancien "facile" est devenu "moyen", l'ancien "moyen" est "difficile"
    static const char* const BEST[] = {"rainBestE", "rainBest0", "rainBest"};
    static int16_t pop[1100];  // « pop » : un son qui tombe vite, avec un eclat au debut
    float phase = 0;
    for (int i = 0; i < 1100; i++) {
        phase += TWO_PI * (180 + 1100 * expf(-i / 160.0f)) / 11025;
        const float click = (int(esp_random() % 2001) - 1000) * 14 * expf(-i / 45.0f);
        pop[i] = int16_t(constrain(sinf(phase) * 24000 * expf(-i / 300.0f) + click, -30000.0f, 30000.0f));
    }
    static const char* const HEART[] = {".r.r.", "rrrrr", "rrrrr", ".rrr.", "..r.."};
    constexpr int WORDS = 8, GROUND = 112;
    struct Falling {
        const char* word = nullptr;
        float x, y;
    };
    int level = constrain(Config::getInt("rainLevel", 1), 0, 2);
    std::unique_ptr<Sparks<120>> memory(new (std::nothrow) Sparks<120>);
    if (!memory) return noMemory("Word Rain");
    Sparks<120>& sparks = *memory;
    for (;;) {
        level = chooseLevel(g, "WORD RAIN", level);
        if (level < 0) return;
        Config::set("rainLevel", level);
        const float fall = level == 0 ? 5 : level == 1 ? 8 : 13, faster = level == 0 ? 0.1f : level == 1 ? 0.25f : 0.5f;
        const int pause = level == 0 ? 4800 : level == 1 ? 3400 : 2600;
        Falling words[WORDS];
        String typed;
        int lives = 3, score = 0;
        uint32_t next = millis(), last = micros();
        while (lives > 0) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.del && typed.length()) typed.remove(typed.length() - 1);
            for (char c : keys.word) {
                if (Player::isEscape(c)) return;
                if (isalpha(c) && typed.length() < 12) typed += char(tolower(c));
                if (c == ' ') typed = "";
            }
            const float dt = min(0.05f, (micros() - last) / 1e6f);
            last = micros();
            int shown = 0;
            for (const Falling& f : words) shown += f.word ? 1 : 0;
            if (int32_t(millis() - next) > 0 || !shown) {
                for (Falling& f : words) {
                    if (f.word) continue;
                    const auto& list = WORD_LISTS[I18n::lang()];
                    f.word = list.words[esp_random() % list.count];
                    f.x = 4 + esp_random() % max(1, 232 - Pixels::width(f.word, 2));
                    f.y = 2;
                    break;
                }
                next = millis() + max(pause * 2 / 5, pause - score * 40);
            }
            for (Falling& f : words) {
                if (!f.word) continue;
                f.y += (fall + score * faster) * dt;
                const float middle = f.x + Pixels::width(f.word, 2) / 2;
                if (typed == f.word) {
                    for (int i = 0; f.word[i]; i++) {  // chaque lettre eclate
                        sparks.burst(f.x + i * 12 + 5, f.y + 7, i % 3 == 0 ? LIGHT : i % 3 == 1 ? SUN : THEME, 9, 75);
                    }
                    f.word = nullptr;
                    typed = "";
                    score++;
                    M5Cardputer.Speaker.playRaw(pop, 1100, 11025, false, 1, 1, true);
                } else if (f.y + 14 > GROUND) {
                    sparks.burst(middle, GROUND, BAD, 16);
                    f.word = nullptr;
                    lives--;
                    beep(180, 200);
                }
            }
            g.fillScreen(BACK);
            const uint32_t now = millis();
            for (int i = 0; i < 40; i++) {  // la pluie, au fond
                const int x = (i * 53 + 7) % 240, y = (i * 37 + now / (6 + i % 4)) % GROUND;
                g.drawFastVLine(x, y, 4, JEANS);
            }
            for (const Falling& f : words) {
                if (!f.word) continue;
                const bool started = typed.length() && strncmp(f.word, typed.c_str(), typed.length()) == 0;
                for (int i = 0; f.word[i]; i++) {
                    const int x = f.x + i * 12;
                    Pixels::letter(g, f.word[i], x + 1, int(f.y) + 1, 2, GREY);  // ombre
                    Pixels::letter(g, f.word[i], x, f.y, 2, started && i < int(typed.length()) ? SUN : LIGHT);
                }
            }
            sparks.draw(g, dt);
            g.fillRect(0, GROUND, 240, 3, GOOD);
            for (int x = 3; x < 240; x += 11) g.fillRect(x, GROUND - 2, 2, 2, GOOD);
            g.fillRect(0, GROUND + 3, 240, 20, WOOD);
            Pixels::text(g, typed.length() ? typed.c_str() : "", 6, 119, 2, LIGHT);
            g.fillRect(6 + typed.length() * 12, 131, 10, 2, (now / 300) % 2 ? LIGHT : WOOD);
            for (int i = 0; i < lives; i++) art(g, HEART, 5, 222 - i * 18, 120, 3, THEME, false);
            g.setTextColor(SUN);
            g.drawRightString(String(score), 166, 118);
            g.show();
            delay(10);
        }
        if (!again("Game over", String(tr("Words")) + " : " + String(score),
                   String(tr("Best")) + " : " + String(best(BEST[level], score)))) {
            return;
        }
    }
}
