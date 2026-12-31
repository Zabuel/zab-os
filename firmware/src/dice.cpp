// Des : on choisit leur nombre, chacun tourne en 3D, ralentit, s'arrete sur sa
// valeur puis rejoint le bandeau du bas.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifiUI.h>
#include <math.h>
#include <atomic>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr int MAX_DICE = 6;
constexpr int AREA_X = 60, AREA_Y = 21, AREA_W = 120, AREA_H = 79;  // le de qui tourne
constexpr float HALF = 20.0f, EYE = 300.0f;                         // demi-arete, recul de l'oeil
constexpr uint32_t ROLL_MS = 1000;

struct Vec {
    float x, y, z;
};

struct Matrix {
    float m[3][3];
    Vec operator*(const Vec& v) const {
        return {m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
                m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z};
    }
    Matrix operator*(const Matrix& o) const {
        Matrix r;
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) r.m[i][j] = m[i][0] * o.m[0][j] + m[i][1] * o.m[1][j] + m[i][2] * o.m[2][j];
        }
        return r;
    }
};

// Rotation autour d'un axe unitaire
Matrix rotation(const Vec& a, float angle) {
    const float c = cosf(angle), s = sinf(angle), t = 1 - c;
    return {{{t * a.x * a.x + c, t * a.x * a.y - s * a.z, t * a.x * a.z + s * a.y},
             {t * a.x * a.y + s * a.z, t * a.y * a.y + c, t * a.y * a.z - s * a.x},
             {t * a.x * a.z - s * a.y, t * a.y * a.z + s * a.x, t * a.z * a.z + c}}};
}

// Faces d'un de : normale, les deux directions de la face, valeur
struct Face {
    Vec n, u, v;
    int value;
};

const Face FACES[] = {
    {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}, 1},  {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}, 6},
    {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}, 2}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}, 5},
    {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}, 3}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}, 4},
};

// Points d'une valeur sur une grille de -1 a 1
int pips(int value, int8_t out[6][2]) {
    int count = 0;
    auto add = [&](int x, int y) {
        out[count][0] = x;
        out[count][1] = y;
        count++;
    };
    if (value & 1) add(0, 0);
    if (value > 1) {
        add(-1, -1);
        add(1, 1);
    }
    if (value > 3) {
        add(-1, 1);
        add(1, -1);
    }
    if (value == 6) {
        add(-1, 0);
        add(1, 0);
    }
    return count;
}

// Rotation qui amene la face "value" vers nous
Matrix facing(int value) {
    const Vec X = {1, 0, 0}, Y = {0, 1, 0};
    switch (value) {
        case 6: return rotation(Y, PI);
        case 2: return rotation(Y, -HALF_PI);
        case 5: return rotation(Y, HALF_PI);
        case 3: return rotation(X, HALF_PI);
        case 4: return rotation(X, -HALF_PI);
        default: return rotation(X, 0);
    }
}

// Leger biais : on voit toujours trois faces, celle du resultat devant
Matrix viewed(const Matrix& die) { return rotation({1, 0, 0}, 0.32f) * rotation({0, 1, 0}, -0.40f) * die; }

uint16_t shade(uint16_t tint, float light) {
    const int r = (tint >> 11) * light, g = ((tint >> 5) & 63) * light, b = (tint & 31) * light;
    return (r << 11) | (g << 5) | b;
}

void drawCube(const Matrix& turn) {
    CardputerWifi::buffered(AREA_X, AREA_Y, AREA_W, AREA_H, [&]() {
        auto& g = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        g.fillRect(AREA_X + ox, AREA_Y + oy, AREA_W, AREA_H, BLACK);
        const float cx = AREA_X + AREA_W / 2 + ox, cy = AREA_Y + AREA_H / 2 + oy;
        auto project = [&](const Vec& p, int& x, int& y) {
            const float scale = EYE / (EYE - p.z);
            x = lroundf(cx + p.x * scale);
            y = lroundf(cy - p.y * scale);
        };
        for (const Face& face : FACES) {
            const Vec n = turn * face.n, u = turn * face.u, v = turn * face.v;
            if (n.z * EYE <= HALF) continue;  // face cachee
            auto at = [&](float a, float b) {
                return Vec{(n.x + u.x * a + v.x * b) * HALF, (n.y + u.y * a + v.y * b) * HALF,
                           (n.z + u.z * a + v.z * b) * HALF};
            };
            int x[4], y[4];
            const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
            for (int i = 0; i < 4; i++) project(at(corners[i][0], corners[i][1]), x[i], y[i]);
            const uint16_t ink = shade(color(), 0.35f + 0.65f * max(0.0f, n.z));
            g.fillTriangle(x[0], y[0], x[1], y[1], x[2], y[2], ink);
            g.fillTriangle(x[0], y[0], x[2], y[2], x[3], y[3], ink);
            for (int i = 0; i < 4; i++) g.drawLine(x[i], y[i], x[(i + 1) % 4], y[(i + 1) % 4], BLACK);

            // Chaque point est dessine dans le plan de sa face : il suit la perspective
            int8_t dots[6][2];
            const int count = pips(face.value, dots);
            for (int d = 0; d < count; d++) {
                const float a = dots[d][0] * 0.55f, b = dots[d][1] * 0.55f;
                int px, py, lastX = 0, lastY = 0, mx, my;
                project(at(a, b), mx, my);
                for (int k = 0; k <= 8; k++) {
                    const float angle = k * TWO_PI / 8;
                    project(at(a + 0.19f * cosf(angle), b + 0.19f * sinf(angle)), px, py);
                    if (k) g.fillTriangle(mx, my, lastX, lastY, px, py, BLACK);
                    lastX = px;
                    lastY = py;
                }
            }
        }
    });
}

// Petit de du bandeau ; value 0 : emplacement libre
void drawSmall(int index, int value) {
    auto& g = CardputerWifi::gfx();
    const int x = 4 + index * 28 + CardputerWifi::dx(), y = 106 + CardputerWifi::dy();
    if (!value) {
        g.drawRoundRect(x, y, 26, 26, 4, DIM);
        return;
    }
    g.fillRoundRect(x, y, 26, 26, 4, color());
    int8_t dots[6][2];
    const int count = pips(value, dots);
    for (int d = 0; d < count; d++) g.fillCircle(x + 13 + dots[d][0] * 7, y + 13 - dots[d][1] * 7, 2, BLACK);
}

struct Table {
    int count;                  // nombre de des choisi
    int values[MAX_DICE] = {0};  // 0 : pas encore lance
    int thrown = 0;             // des arrives dans le bandeau
    Matrix pose = viewed(facing(1));
};

// Les textes de part et d'autre du de
void drawSides(const Table& table, bool rolling) {
    CardputerWifi::buffered(0, 21, AREA_X, AREA_H, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(CardputerWifi::dx(), 21 + y, AREA_X, AREA_H, BLACK);
        g.setTextColor(DARKGREY);
        g.drawCentreString(tr(rolling ? N_("Die") : N_("Dice")), 30 + CardputerWifi::dx(), 40 + y);
        g.setFont(&Fonts::bold12);
        g.setTextColor(color());
        g.drawCentreString(rolling ? String(table.thrown + 1) + "/" + String(table.count) : String(table.count),
                           30 + CardputerWifi::dx(), 62 + y);
        g.setFont(&Fonts::small);
    });
    CardputerWifi::buffered(240 - AREA_X, 21, AREA_X, AREA_H, [&]() {
        auto& g = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        g.fillRect(240 - AREA_X + x, 21 + y, AREA_X, AREA_H, BLACK);
        g.setTextColor(DARKGREY);
        if (!rolling && !table.thrown) {
            g.drawCentreString("Enter", 210 + x, 46 + y);
            g.drawCentreString(tr("to roll"), 210 + x, 64 + y);
            return;
        }
        int total = 0;
        for (int i = 0; i < table.thrown; i++) total += table.values[i];
        g.drawCentreString(tr("Total"), 210 + x, 40 + y);
        g.setFont(&Fonts::bold12);
        g.setTextColor(WHITE);
        g.drawCentreString(String(total), 210 + x, 62 + y);
        g.setFont(&Fonts::small);
    });
}

void drawBand(const Table& table) {
    CardputerWifi::buffered(0, 101, 240, 34, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(CardputerWifi::dx(), 101 + y, 240, 34, BLACK);
        g.drawFastHLine(CardputerWifi::dx(), 101 + y, 240, DIM);
        for (int i = 0; i < table.count; i++) drawSmall(i, i < table.thrown ? table.values[i] : 0);
        g.setTextColor(DARKGREY);
        g.drawRightString(tr("Fn + Aa : Help"), 232 + CardputerWifi::dx(), 119 + y);
    });
}

void drawScreen(const Table& table) {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader("DICE", "");
    drawSides(table, false);
    drawCube(table.pose);
    drawBand(table);
}

// Le son d'un de : des « tocs » de bois qui montent et s'espacent tant qu'il tourne.
// Calcule sur l'autre coeur : sur celui de l'ecran, il arretait l'animation.
struct Suspense {
    static constexpr int BLOCK = 512, RATE = 11025, CHANNEL = 1;
    // Le de parait arrete aux 8/10 du lancer (il ne lui reste que quelques degres) : les tocs finissent la
    static constexpr int ROLL = RATE * (ROLL_MS * 8 / 10) / 1000;
    int slot = 0, at = 0, end = 0;
    std::atomic<bool> quit{false}, finished{true};

    ~Suspense() { cancel(); }
    void start() {
        cancel();
        at = 0;
        end = ROLL;
        quit = false;
        finished = false;
        if (xTaskCreatePinnedToCore(run, "dice", 4096, this, 2, nullptr, PRO_CPU_NUM) != pdPASS) finished = true;
    }
    void cancel() {  // attend la fin de la tache
        quit = true;
        while (!finished) delay(2);
    }
    bool done() const { return finished && !M5Cardputer.Speaker.isPlaying(CHANNEL); }
    static float wave(int i, float hz) { return sinf(6.2831853f * hz * i / RATE); }

    float next() const {
        static const int WHEN[] = {0, 70, 145, 230, 325, 430, 545, 670};  // ms
        static const float NOTE[] = {523, 587, 659, 784, 880, 1047, 1175, 1319};
        int k = 7;
        while (k && at < WHEN[k] * RATE / 1000) k--;
        const int i = at - WHEN[k] * RATE / 1000;
        return (wave(i, NOTE[k]) * expf(-i / 160.0f) + 0.35f * wave(i, NOTE[k] * 2.76f) * expf(-i / 60.0f)) * 13000;
    }
    static void run(void* self) {
        Suspense& sound = *static_cast<Suspense*>(self);
        static int16_t blocks[3][BLOCK];
        while (sound.at < sound.end && !sound.quit) {
            if (M5Cardputer.Speaker.isPlaying(CHANNEL) >= 2) {
                delay(4);
                continue;
            }
            for (int i = 0; i < BLOCK; i++, sound.at++) {
                blocks[sound.slot][i] = sound.at < sound.end ? int16_t(constrain(sound.next(), -30000.0f, 30000.0f)) : 0;
            }
            M5Cardputer.Speaker.playRaw(blocks[sound.slot], BLOCK, RATE, false, 1, CHANNEL, false);
            sound.slot = (sound.slot + 1) % 3;
        }
        sound.finished = true;
        vTaskDelete(nullptr);
    }
};

// Un de : il tourne vite puis ralentit jusqu'a presenter sa valeur. Renvoie
// false si on demande a partir
bool spin(Table& table, int value, Suspense& sound) {
    Vec axis = {float(int(esp_random() % 201) - 100), float(int(esp_random() % 201) - 100),
                float(int(esp_random() % 81) - 40)};
    const float length = sqrtf(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    if (length < 20) axis = {0.6f, 0.8f, 0};
    else axis = {axis.x / length, axis.y / length, axis.z / length};
    const float turns = TWO_PI * (2.5f + (esp_random() % 100) / 100.0f);
    const Matrix target = facing(value);

    const uint32_t start = millis();
    while (true) {
        const float t = min(1.0f, (millis() - start) / float(ROLL_MS));
        const float left = (1 - t) * (1 - t) * (1 - t);  // ce qui reste a tourner
        table.pose = viewed(rotation(axis, turns * left) * target);
        drawCube(table.pose);
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return false;
        for (char c : keys.word) {
            if (isEscape(c)) return false;
        }
        if (t >= 1) return true;
        delay(8);
    }
}

bool roll(Table& table) {
    table.thrown = 0;
    for (int i = 0; i < table.count; i++) table.values[i] = 1 + esp_random() % 6;
    drawBand(table);
    Suspense sound;
    while (table.thrown < table.count) {
        drawSides(table, true);
        sound.start();
        if (!spin(table, table.values[table.thrown], sound)) {
            sound.cancel();
            M5Cardputer.Speaker.stop(1);
            return false;
        }
        table.thrown++;
        drawBand(table);
    }
    drawSides(table, false);
    return true;
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Up / Down : Number of dice",
        "Enter : Roll the dice",
        "Space : Roll the dice",
        "C : Change the color",
        "Del : Back",
        "Esc : Back to Game menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

}  // namespace

void runDice() {
    openApp();
    Table table;
    table.count = constrain(Config::getInt("diceCount", 2), 1, MAX_DICE);
    bool help = false;
    drawScreen(table);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del && !help) return;
        bool closeHelp = help && keys.del, launch = !help && keys.enter;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == CardputerWifi::HELP_KEY) {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
            } else if (c == ';' || c == '.') {
                table.count = constrain(table.count + (c == ';' ? 1 : -1), 1, MAX_DICE);
                Config::set("diceCount", table.count);
                table.thrown = 0;
                drawSides(table, false);
                drawBand(table);
            } else if (c == 'c' || c == 'C') {
                stepColor();
                drawScreen(table);
            } else if (c == ' ') {
                launch = true;
            }
        }
        if (closeHelp) {
            help = false;
            drawScreen(table);
        }
        if (launch && !help && !roll(table)) return;
        delay(10);
    }
}
