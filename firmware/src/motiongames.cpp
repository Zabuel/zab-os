// Jeux qu'on tient dans la main : PassBomb, labyrinthe a bille, equilibriste.
#include <math.h>
#include <memory>

#include "apps.h"
#include "i18n.h"
#include "bomb.h"
#include "browser.h"
#include "config.h"
#include "game.h"
#include "marble.h"
#include "rope.h"
#include "storage.h"
#include "wav.h"
#include "player.h"
#include "widgets.h"

using namespace Game;

namespace {

// ------------------------------------------------------------------ PassBomb

// Duree de la meche : entre deux bornes reglables de 20 s a 2 min 30
void bombOptions() {
    int low = Config::getInt("potatoMin", 20), high = Config::getInt("potatoMax", 150), row = 0;
    auto& lcd = M5Cardputer.Display;
    for (bool redraw = true;;) {
        if (redraw) {
            lcd.fillScreen(BLACK);
            lcd.setTextColor(Player::color());
            lcd.drawString(tr("OPTIONS : Fuse"), 6, 2);
            const String lines[] = {String(tr("Shortest")) + " : " + String(low) + " s", String(tr("Longest")) + " : " + String(high) + " s"};
            for (int i = 0; i < 2; i++) {
                lcd.setTextColor(i == row ? BLACK : WHITE, i == row ? Player::color() : BLACK);
                lcd.drawString(lines[i], 6, 36 + i * 24);
            }
            lcd.setTextColor(DARKGREY, BLACK);
            lcd.drawCentreString(tr("Up / Down, then Left / Right"), 120, 98);
            redraw = false;
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys) || keys.enter) break;
        for (char c : keys.word) {
            if (c == ';' || c == '.') row = c == '.';
            const int step = c == '/' ? 5 : c == ',' ? -5 : 0;
            if (row == 0) low = constrain(low + step, 20, high);
            else high = constrain(high + step, low, 150);
            redraw = true;
        }
        delay(10);
    }
    Config::set("potatoMin", low);
    Config::set("potatoMax", high);
}

// La meche qui se consume : un souffle qui vacille et des crepitements, calcules par blocs
struct Fuse {
    static constexpr int RATE = 22050, BLOCK = 1024, KNOT = RATE / 40;

    // Filtre resonant : une bande de frequences autour de "hz"
    struct Ring {
        float gain, a, b, y1 = 0, y2 = 0;
        Ring(float hz, float width) {
            const float k = expf(-PI * width / RATE);
            gain = 1 - k;
            a = 2 * k * cosf(TWO_PI * hz / RATE);
            b = k * k;
        }
        float operator()(float v) {
            const float y = v * gain + a * y1 - b * y2;
            y2 = y1;
            y1 = y;
            return y;
        }
    };

    int16_t blocks[3][BLOCK];
    int slot = 0, sample = 0, wait = 1;
    Ring air{4200, 2500}, wood{2600, 900};
    float before = 0, from = 0.6f, to = 0.6f, pop = 0, decay = 0;

    static float unit() { return esp_random() / 4294967295.0f; }

    void feed() {
        if (M5Cardputer.Speaker.isPlaying(1) >= 2) return;
        int16_t* out = blocks[slot];
        for (int i = 0; i < BLOCK; i++) {
            if (sample == KNOT) {
                sample = 0;
                from = to;
                to = 0.35f + 0.65f * unit();
            }
            const float flicker = from + (to - from) * sample++ / KNOT;
            const float noise = 2 * unit() - 1;
            float crack = 0;
            if (--wait <= 0) {  // un nouveau crepitement, parfois bien plus fort
                wait = 1 + int(-logf(1 - 0.999f * unit()) * RATE / 55);
                const float strength = 0.15f + 0.85f * unit();
                pop = strength * strength * sqrtf(strength) * (unit() < 0.06f ? 4.5f : 2.0f);
                decay = expf(-4.0f / (8 + esp_random() % 82));
            }
            if (pop > 0.001f) {
                crack = (2 * unit() - 1) * pop;
                pop *= decay;
            }
            const float mix = (0.55f * (noise - before) + 0.25f * air(noise)) * flicker + crack + 0.5f * wood(crack);
            before = noise;
            out[i] = int16_t(constrain(mix * 4900, -32000.0f, 32000.0f));
        }
        M5Cardputer.Speaker.playRaw(out, BLOCK, RATE, false, 1, 1, false);
        slot = (slot + 1) % 3;
    }
};

// Un son de la boite a sons ("Magic", "Sad trombone"), lu sur la carte ; Del ou Esc le coupe. Faux s'il n'y est pas
bool boxSound(const char* wanted) {
    String path;
    for (const String& file : listFiles(ZAB_SOUNDBOX, ".wav")) {
        if (file.indexOf(wanted) >= 0) path = String(ZAB_SOUNDBOX) + "/" + file;
    }
    constexpr int CHUNK = 1024, CHANNEL = 2;
    std::unique_ptr<int16_t[]> blocks(new (std::nothrow) int16_t[3 * CHUNK]);
    File file = path.length() ? SD.open(path) : File();
    Wave wave;
    if (!blocks || !file || !readWave(file, wave) || !file.seek(wave.start)) return false;
    uint32_t sent = 0;
    int slot = 0;
    while (sent < wave.size && !leaving(CardputerWifi::readKeys())) {
        if (M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
            int16_t* block = blocks.get() + slot * CHUNK;
            const int bytes = file.read(reinterpret_cast<uint8_t*>(block), min<uint32_t>(CHUNK * 2, wave.size - sent));
            if (bytes < 2) break;
            M5Cardputer.Speaker.playRaw(block, bytes / 2, wave.rate, wave.stereo, 1, CHANNEL);
            sent += bytes;
            slot = (slot + 1) % 3;
        }
        delay(5);
    }
    while (M5Cardputer.Speaker.isPlaying(CHANNEL) && !leaving(CardputerWifi::readKeys())) delay(5);
    M5Cardputer.Speaker.stop(CHANNEL);
    while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);  // les blocs vont etre liberes
    file.close();
    return true;
}

void bombHelp() {
    static const char* const LINES[] = {
        "Up / Down : Volume",
        "Left / Right : Brightness",
        "Opt : Screen off / on",
        "Fn + Opt : Fuse (at start)",
        tr("Del : Back"),
        "Esc : Back to Game menu",
    };
    Player::drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0, false);
}

// Fleches : haut / bas le volume, gauche / droite la luminosite. Renvoie le texte a montrer, sinon vide
String bombSetting(char c) {
    if (c == ';' || c == '.') {
        Player::volume = constrain(Player::volume + (c == ';' ? 5 : -5), 0, 100);
        Player::applySettings();
        return String(tr("Volume")) + " : " + String(Player::volume) + " %";
    }
    if (c == ',' || c == '/') {
        Player::stepBrightness(c == '/');
        return String(tr("Brightness")) + " : " + String(Player::brightness) + " %";
    }
    return String();
}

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

// La bombe en gros pixels ; les etincelles au bout de la meche changent a chaque image
void drawBomb(Canvas& g, int wobble, int frame, const String& note = String()) {
    constexpr int S = 6, TOP = 27;
    const int left = 82 + wobble;
    g.fillScreen(BACK);
    for (int y = 0; y < BOMB_SIZE; y++) {
        for (int x = 0; x < BOMB_SIZE; x++) {
            const char c = BOMB_ART[y][x];
            if (c == '.') continue;
            const Ink ink = c == 'o' ? THEME : c == 'b' ? GREY : c == 'f' ? SUN : LIGHT;
            g.fillRect(left + x * S, TOP + y * S, S, S, ink);
        }
    }
    static const int8_t SPARKS[2][7][3] = {{{0, 0, 1}, {0, -2, 1}, {2, 0, 1}, {0, 2, 0}, {-1, -1, 0}, {2, -2, 0}, {2, 2, 0}},
                                           {{0, 0, 1}, {-1, -2, 0}, {1, -1, 1}, {1, 1, 1}, {3, -1, 0}, {2, 1, 0}, {0, -3, 0}}};
    for (const auto& spark : SPARKS[frame % 2]) {
        g.fillRect(left + (BOMB_SPARK_X + spark[0]) * S, TOP + (BOMB_SPARK_Y + spark[1]) * S, S, S, spark[2] ? SUN : BAD);
    }
    g.setTextColor(THEME);
    g.drawCentreString(tr("Pass it on !"), 120, 2);
    g.setTextColor(LIGHT);
    g.drawCentreString(note, 120, 119);
    g.show();
}

// ------------------------------------------------------- labyrinthe a bille

constexpr int COLS = 14, ROWS = 8, CELL = 16, LEFT = 7, TOP = 2;
constexpr int ART = 3;  // un point des dessins (bille, trou)
constexpr int PIXEL = 2, MIDDLE = CELL / 2 + 1;  // un point du dessin ; centre d'une case, murs compris
constexpr uint8_t EAST = 1, SOUTH = 2;  // murs d'une case
constexpr float BALL = 5.6f;

struct Maze {
    uint8_t walls[ROWS][COLS];
    bool hole[ROWS][COLS];

    // Parcours en profondeur : un seul chemin entre deux cases, donc toujours faisable
    void build() {
        uint16_t stack[ROWS * COLS];
        int16_t from[ROWS * COLS];
        for (auto& row : walls) {
            for (auto& cell : row) cell = EAST | SOUTH;
        }
        memset(hole, 0, sizeof(hole));
        for (auto& f : from) f = -1;
        int top = 0;
        stack[top++] = 0;
        from[0] = 0;
        while (top) {
            const int at = stack[top - 1], x = at % COLS, y = at / COLS;
            int next[4], count = 0;
            if (x && from[at - 1] < 0) next[count++] = at - 1;
            if (x < COLS - 1 && from[at + 1] < 0) next[count++] = at + 1;
            if (y && from[at - COLS] < 0) next[count++] = at - COLS;
            if (y < ROWS - 1 && from[at + COLS] < 0) next[count++] = at + COLS;
            if (!count) {
                top--;
                continue;
            }
            const int to = next[esp_random() % count];
            const int first = min(at, to);
            walls[first / COLS][first % COLS] &= abs(to - at) == 1 ? ~EAST : ~SOUTH;
            from[to] = at;
            stack[top++] = to;
        }
        bool way[ROWS * COLS] = {false};
        for (int at = ROWS * COLS - 1; at; at = from[at]) way[at] = true;
        way[0] = true;
        // Les trous sont hors du chemin, pres de lui pour qu'ils genent
        for (int placed = 0, tries = 0; placed < 9 && tries < 600; tries++) {
            const int at = esp_random() % (ROWS * COLS), x = at % COLS, y = at / COLS;
            if (way[at] || hole[y][x] || (x < 2 && y < 2)) continue;
            hole[y][x] = true;
            placed++;
        }
    }

    // Repousse la bille hors d'un mur et annule la vitesse qui l'y poussait
    static void push(float& x, float& y, float& vx, float& vy, float x0, float y0, float x1, float y1) {
        const float nx = constrain(x, x0, x1), ny = constrain(y, y0, y1);
        float dx = x - nx, dy = y - ny;
        const float d = sqrtf(dx * dx + dy * dy);
        if (d >= BALL || d < 0.001f) return;
        dx /= d;
        dy /= d;
        x = nx + dx * BALL;
        y = ny + dy * BALL;
        const float into = vx * dx + vy * dy;
        if (into < 0) {
            vx -= 1.3f * into * dx;
            vy -= 1.3f * into * dy;
        }
    }

    void collide(float& x, float& y, float& vx, float& vy) const {
        const int cx = (x - LEFT - 1) / CELL, cy = (y - TOP - 1) / CELL;
        for (int r = max(0, cy - 1); r <= min(ROWS - 1, cy + 1); r++) {
            for (int c = max(0, cx - 1); c <= min(COLS - 1, cx + 1); c++) {
                const float left = LEFT + 1 + c * CELL, top = TOP + 1 + r * CELL;
                if (walls[r][c] & EAST) push(x, y, vx, vy, left + CELL, top, left + CELL, top + CELL);
                if (walls[r][c] & SOUTH) push(x, y, vx, vy, left, top + CELL, left + CELL, top + CELL);
            }
        }
        const float right = LEFT + 1 + COLS * CELL, bottom = TOP + 1 + ROWS * CELL;
        x = constrain(x, LEFT + 1 + BALL, right - BALL);
        y = constrain(y, TOP + 1 + BALL, bottom - BALL);
    }

    // Un petit dessin en gros pixels, coin en haut a gauche
    static void sprite(Canvas& g, const char* const* art, int rows, int left, int top, int size, uint8_t ink = THEME) {
        for (int r = 0; r < rows; r++) {
            for (int c = 0; art[r][c]; c++) {
                if (art[r][c] == '#') g.fillRect(left + c * size, top + r * size, size, size, ink);
            }
        }
    }

    void draw(Canvas& g, float x, float y) const {
        g.fillScreen(BACK);
        g.fillRect(LEFT, TOP, COLS * CELL + PIXEL, PIXEL, THEME);
        g.fillRect(LEFT, TOP, PIXEL, ROWS * CELL + PIXEL, THEME);
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                const int left = LEFT + c * CELL, top = TOP + r * CELL;
                if (walls[r][c] & EAST) g.fillRect(left + CELL, top, PIXEL, CELL + PIXEL, THEME);
                if (walls[r][c] & SOUTH) g.fillRect(left, top + CELL, CELL + PIXEL, PIXEL, THEME);
                if (hole[r][c]) sprite(g, HOLE_ART, 4, left + 3, top + 3, ART, GREY);
            }
        }
        sprite(g, FLAG_ART, 5, LEFT + (COLS - 1) * CELL + 3, TOP + (ROWS - 1) * CELL + 3, PIXEL);  // l'arrivee
        // La bille avance de point en point, sur la meme grille que les murs
        sprite(g, MARBLE_ART, 4, LEFT + PIXEL * lroundf((x - 6 - LEFT) / PIXEL), TOP + PIXEL * lroundf((y - 6 - TOP) / PIXEL), ART, BAD);
        g.show();
    }
};

// ------------------------------------------------------------- equilibriste

constexpr int SIZE = 3, FEET_X = 120, FEET_Y = 118;  // un point du funambule ; ses pieds sur la corde

Ink inkOf(char c) {
    switch (c) {
        case 't': return THEME;
        case 'r': case 'b': return BAD;
        case 'w': return LIGHT;
        case 's': case 'S': return SKIN;
        case 'y': return SUN;
        case 'o': return WOOD;
        case 'p': return JEANS;
        default: return BACK;
    }
}

// Le decor puis le funambule penche de "angle" autour de ses pieds, "drop" pixels plus bas quand il tombe
void drawRope(Canvas& g, float angle, int drop, float wind, float seconds) {
    g.fillScreen(BACK);
    static const uint8_t STARS[][2] = {{20, 28}, {52, 52}, {34, 78}, {66, 22}, {190, 62}, {222, 34}, {206, 86}, {170, 24}};
    for (const auto& star : STARS) g.fillRect(star[0], star[1], 2, 2, GREY);
    static const char* const MOON[] = {"..###", ".##..", "###..", "###..", "###..", ".##..", "..###"};
    for (int r = 0; r < 7; r++) {
        for (int c = 0; c < 5; c++) {
            if (MOON[r][c] == '#') g.fillRect(196 + c * 3, 16 + r * 3, 3, 3, SUN);
        }
    }
    for (int x = 0; x <= 228; x += 228) {  // les deux mats et leurs echelles
        g.fillRect(x, 112, 12, 4, THEME);
        g.fillRect(x + 4, 116, 4, 19, WOOD);
        for (int y = 120; y < 135; y += 6) g.fillRect(x + 2, y, 8, 2, WOOD);
    }
    for (int x = 12; x < 228; x += 2) {  // la corde, un peu creusee
        const float t = (x < 120 ? x - 12 : 228 - x) / 108.0f;
        g.fillRect(x, 114 + 2 * lroundf(t * 2), 2, 2, WOOD);
    }
    // Chaque carre de 2 pixels est ramene dans le dessin droit : aucune fente quand il penche
    const float s = sinf(angle), c = cosf(angle);
    for (int y = 0; y < 135; y += 2) {
        for (int x = 40; x < 200; x += 2) {
            const float dx = x + 1 - FEET_X, dy = y + 1 - FEET_Y - drop;
            const int col = floorf((dx * c + dy * s) / SIZE + ROPE_HALF);
            const int row = floorf((dy * c - dx * s) / SIZE + ROPE_HEIGHT);
            if (col < 0 || col >= ROPE_WIDTH || row < 0 || row >= ROPE_HEIGHT) continue;
            const char dot = ROPE_MAN[row][col < ROPE_HALF ? col : ROPE_WIDTH - 1 - col];
            if (dot != '.') g.fillRect(x, y, 2, 2, inkOf(dot));
        }
    }
    g.setTextColor(LIGHT);
    g.drawString(String(seconds, 1) + " s", 4, 2);
    // Le vent : des fleches dans son sens, d'autant plus nombreuses qu'il est fort
    const int arrows = min(3, int(fabsf(wind) * 2) + 1), way = wind > 0 ? 1 : -1;
    for (int i = 0; i < arrows; i++) {
        const int x = 120 + (i * 10 - (arrows - 1) * 5) * way;
        for (int k = -2; k <= 2; k++) g.fillRect(x - abs(k) * 2 * way, 10 + k * 2, 2, 2, SKY);
    }
    g.show();
}

}  // namespace

void runPassBomb() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("PassBomb");
    static const char* const RULES[] = {"A secret fuse is burning.", "Pass the Cardputer around.",
                                        "Holding it at the bang : lost !", "Fn + Opt : Fuse length",
                                        "Fn + Aa : Help"};
    for (;;) {
        char key = 0;
        if (!intro("PASSBOMB", RULES, 5, "\x02\x01", &key)) return;
        if (key == CardputerWifi::HELP_KEY) {
            bombHelp();
            for (;;) {  // Del referme l'aide
                const CardputerWifi::Keys keys = CardputerWifi::readKeys();
                if (leaving(keys)) break;
                for (char c : keys.word) Player::scrollHelp(c);
                delay(10);
            }
            continue;
        }
        if (key) {
            bombOptions();
            continue;
        }
        do {
            const int low = Config::getInt("potatoMin", 20), high = Config::getInt("potatoMax", 150);
            const uint32_t fuse = (low + esp_random() % (max(high - low, 0) + 1)) * 1000UL, start = millis();
            std::unique_ptr<Fuse> burning(new (std::nothrow) Fuse);
            if (!burning) return noMemory("PassBomb");
            int frame = -1;
            bool help = false;
            String note;
            uint32_t noteUntil = 0;
            // La meche gresille toujours pareil : rien n'annonce la fin
            while (millis() - start < fuse) {
                burning->feed();
                if ((millis() - start) / 120 != uint32_t(frame)) {
                    frame = (millis() - start) / 120;
                    if (!help) drawBomb(g, (frame / 4) % 2 ? 2 : -2, frame, millis() < noteUntil ? note : String());
                }
                const CardputerWifi::Keys keys = CardputerWifi::readKeys();
                bool quit = keys.del && !help;
                if (keys.del && help) help = false;
                for (char c : keys.word) {
                    if (Player::isEscape(c)) {
                        quit = true;
                    } else if (c == CardputerWifi::HELP_KEY) {
                        help = !help;
                        if (help) bombHelp();  // la meche continue de bruler
                    } else if (help) {
                        Player::scrollHelp(c);
                    } else {
                        const String shown = bombSetting(c);
                        if (shown.length()) {
                            note = shown;
                            noteUntil = millis() + 1200;
                        }
                    }
                }
                if (quit) {
                    M5Cardputer.Speaker.stop(1);
                    while (M5Cardputer.Speaker.isPlaying(1)) delay(1);  // les blocs vont etre liberes
                    return;
                }
                delay(4);
            }
            M5Cardputer.Speaker.stop(1);
            while (M5Cardputer.Speaker.isPlaying(1)) delay(1);
            burning.reset();
            bang(g);
        } while (again("BOOM !", "Whoever holds it has lost."));
        return;
    }
}

// La bille qui roule : un grondement d'autant plus fort qu'elle va vite
struct Rolling {
    static constexpr int BLOCK = 512, RATE = 11025, CHANNEL = 1;
    int16_t blocks[3][BLOCK];
    int slot = 0, phase = 0;
    float low = 0, low2 = 0;

    void feed(float speed) {
        if (speed < 6 || M5Cardputer.Speaker.isPlaying(CHANNEL) >= 2) return;
        int16_t* out = blocks[slot];
        const int bump = max(120, int(9000 / (speed + 20)));  // les inegalites du plateau, plus serrees avec la vitesse
        for (int i = 0; i < BLOCK; i++) {
            low += 0.16f * (int(esp_random() % 2001) - 1000 - low);
            low2 += 0.16f * (low - low2);
            if (++phase >= bump) phase = 0;
            out[i] = int16_t(constrain(low2 * (16 + 26.0f * (bump - phase) / bump), -30000.0f, 30000.0f));
        }
        M5Cardputer.Speaker.setChannelVolume(CHANNEL, uint8_t(min(255.0f, 40 + speed * 2)));
        M5Cardputer.Speaker.playRaw(out, BLOCK, RATE, false, 1, CHANNEL, false);
        slot = (slot + 1) % 3;
    }
    ~Rolling() {
        M5Cardputer.Speaker.stop(CHANNEL);
        while (M5Cardputer.Speaker.isPlaying(CHANNEL)) delay(1);
        M5Cardputer.Speaker.setChannelVolume(CHANNEL, 255);
    }
};

void runMarbleMaze() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Marble Maze");
    static const char* const RULES[] = {"Tilt to roll the marble", "to the checkered square.",
                                        "Holes send you back.", "Hold it still, then Enter."};
    if (!intro("MARBLE MAZE", RULES, 4)) return;
    std::unique_ptr<Maze> maze(new (std::nothrow) Maze);
    std::unique_ptr<Rolling> sound(new (std::nothrow) Rolling);
    if (!maze || !sound) return noMemory("Marble Maze");
    Rolling& rolling = *sound;
    for (;;) {
        maze->build();
        float zx = 0, zy = 0, x = LEFT + MIDDLE, y = TOP + MIDDLE, vx = 0, vy = 0;
        slope(zx, zy);  // la tenue du depart est le plat
        const uint32_t start = millis();
        uint32_t last = micros();
        int falls = 0;
        for (;;) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (leaving(keys)) return;
            if (help(keys)) last = micros();
            float sx = zx, sy = zy;
            slope(sx, sy);
            const float dt = min(0.04f, (micros() - last) / 1e6f);
            last = micros();
            for (int step = 0; step < 5; step++) {  // petits pas : aucun mur traverse
                const float h = dt / 5;
                vx += (constrain(sx - zx, -22.0f, 22.0f) * 14 - vx * 1.6f) * h;
                vy += (constrain(sy - zy, -22.0f, 22.0f) * 14 - vy * 1.6f) * h;
                x += vx * h;
                y += vy * h;
                maze->collide(x, y, vx, vy);
            }
            const int c = (x - LEFT - 1) / CELL, r = (y - TOP - 1) / CELL;
            const float dx = x - (LEFT + c * CELL + MIDDLE), dy = y - (TOP + r * CELL + MIDDLE);
            if (maze->hole[r][c] && dx * dx + dy * dy < 22) {
                maze->draw(g, x, y);  // la boule au fond du trou pendant l'explosion
                if (!boxSound("Bomb")) beep(180, 250);
                last = micros();
                falls++;
                x = LEFT + MIDDLE;
                y = TOP + MIDDLE;
                vx = vy = 0;
            }
            rolling.feed(sqrtf(vx * vx + vy * vy));
            maze->draw(g, x, y);
            if (c == COLS - 1 && r == ROWS - 1) break;
            delay(8);
        }
        if (!boxSound("Magic")) beep(1800, 200);
        if (!again("Well done !", String(tr("Duration")) + " : " + String((millis() - start) / 1000) + " s",
                   String(tr("Falls")) + " : " + String(falls))) {
            return;
        }
    }
}

void runTightrope() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Tightrope");
    static const char* const RULES[] = {"Stay up on the rope.", "Tilt left / right to lean", "against the wind.",
                                        "Hold it still, then Enter."};
    if (!intro("TIGHTROPE", RULES, 4)) return;
    for (;;) {
        float zx = 0, zy = 0, angle = (esp_random() % 2 ? 1 : -1) * 0.03f, speed = 0, wind = 0;
        slope(zx, zy);
        const uint32_t start = millis();
        uint32_t last = micros(), gust = start;
        while (fabsf(angle) < 1.1f) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (leaving(keys)) return;
            if (help(keys)) last = micros();
            float sx = zx, sy = zy;
            slope(sx, sy);
            const float seconds = (millis() - start) / 1000.0f;
            const float dt = min(0.04f, (micros() - last) / 1e6f);
            last = micros();
            if (int32_t(millis() - gust) > 0) {
                gust = millis() + 800 + esp_random() % 1500;
                wind = (int(esp_random() % 201) - 100) / 100.0f * (0.4f + min(seconds / 40, 1.6f));
            }
            // Pendule a l'envers : il s'ecroule de plus en plus vite, l'inclinaison le redresse
            speed += (sinf(angle) * 2.6f + wind + constrain(sx - zx, -25.0f, 25.0f) * 0.11f - speed * 0.6f) * dt;
            angle += speed * dt;
            drawRope(g, angle, 0, wind, seconds);
            delay(12);
        }
        const float held = (millis() - start) / 1000.0f;
        for (int fall = 1; fall <= 12; fall++) {  // il bascule et disparait sous la corde
            drawRope(g, angle + (angle > 0 ? 0.14f : -0.14f) * fall, fall * fall, wind, held);
            delay(30);
        }
        if (!boxSound("Sad trombone")) beep(200, 400);
        const int score = held;
        if (!again("Fallen !", String(tr("You held")) + " : " + String(score) + " s", String(tr("Best")) + " : " + String(best("ropeBest", score)) + " s")) {
            return;
        }
    }
}
