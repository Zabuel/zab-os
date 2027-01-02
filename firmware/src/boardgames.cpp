// Jeux de reflexion en pixel art : demineur, pendu, mot mystere, chiffres et lettres.
#include <memory>
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <SD.h>

#include <vector>

#include "apps.h"
#include "game.h"
#include "i18n.h"
#include "pixelart.h"
#include "player.h"
#include "widgets.h"

using namespace Pix;

namespace {

// ------------------------------------------------------------------ commun

// L'aide ; faux si on demande a quitter le jeu
bool help(const char* const* lines, int count) {
    Player::drawHelp(lines, count, 0, false);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return true;
        for (char c : keys.word) {
            if (Player::isEscape(c)) return false;
            if (c == CardputerWifi::HELP_KEY) return true;
            Player::scrollHelp(c);
        }
        delay(10);
    }
}

// Dessine par bandes dans une petite image a nous (quelques Ko) : le double tampon de la bibliotheque
// garde 30 Ko libres et, faute de les trouver, dessine directement a l'ecran, qui scintille.
// "bottom" : ne rafraichir que le haut de l'ecran, pour le chrono
template <class Draw>
void frame(Draw draw, int bottom = 135) {
    M5Canvas canvas(&M5Cardputer.Display);
    canvas.setColorDepth(16);
    int rows = 0;
    for (int height : {45, 27, 17, 9}) {
        if (canvas.createSprite(240, height)) {
            rows = height;
            break;
        }
    }
    if (!rows) {
        draw(M5Cardputer.Display, 0, 0);
        return;
    }
    for (int top = 0; top < bottom; top += rows) {
        draw(canvas, 0, -top);  // toute la scene, decalee : la bande n'en garde que sa part
        canvas.pushSprite(0, top);
    }
}

// Le bandeau de fin, par-dessus le jeu
void banner(lgfx::LovyanGFX& g, int ox, int oy, const char* title, const String& detail, bool won) {
    bevel(g, 36 + ox, 42 + oy, 168, 52, INK, won ? GREEN_ : RED_, won ? rgb(20, 100, 40) : rgb(140, 20, 20), 3);
    label(g, title, 120 + ox, 51 + oy, 2, won ? GREEN_ : RED_, -1);
    mid(g, detail.c_str(), 120 + ox, 73 + oy, 2, WHITE_);
}

// Un mot au hasard de la liste de la langue choisie, sur la carte ; vide : pas de liste
String randomWord(const char* game) {
    const String path = String("/zab/words/") + game + "-" + I18n::CODES[I18n::lang()] + ".txt";
    File file = SD.open(path);
    std::vector<String> words;
    while (file && file.available()) {
        String word = file.readStringUntil('\n');
        word.trim();
        word.toUpperCase();
        if (word.length()) words.push_back(word);
    }
    if (file) file.close();
    if (words.empty()) {
        CardputerWifi::showAndWait("Word list missing", path);
        return String();
    }
    return words[esp_random() % words.size()];
}

char letter(char c) { return (c >= 'a' && c <= 'z') ? c - 32 : (c >= 'A' && c <= 'Z') ? c : 0; }

// ------------------------------------------------------------------ demineur

constexpr int COLS = 16, ROWS = 9, MINES = 25;
constexpr uint8_t MINE = 1, OPEN = 2, FLAG = 4;

struct Field {
    uint8_t cell[ROWS][COLS] = {};
    int x = COLS / 2, y = ROWS / 2, flags = 0, opened = 0;
    bool laid = false, lost = false, won = false;
    uint32_t start = 0, seconds = 0;

    int around(int cx, int cy, uint8_t bit) const {
        int n = 0;
        for (int r = max(cy - 1, 0); r <= min(cy + 1, ROWS - 1); r++) {
            for (int c = max(cx - 1, 0); c <= min(cx + 1, COLS - 1); c++) n += (cell[r][c] & bit) != 0;
        }
        return n;
    }

    // Les mines sont posees au premier coup, loin de la case choisie
    void lay() {
        for (int placed = 0; placed < MINES;) {
            const int c = esp_random() % COLS, r = esp_random() % ROWS;
            if ((cell[r][c] & MINE) || (abs(c - x) <= 1 && abs(r - y) <= 1)) continue;
            cell[r][c] |= MINE;
            placed++;
        }
        laid = true;
        start = millis();
    }

    void reveal() {
        if (cell[y][x] & (OPEN | FLAG)) return;
        if (!laid) lay();
        if (cell[y][x] & MINE) {
            lost = true;
            return;
        }
        int16_t stack[COLS * ROWS];
        int top = 0;
        cell[y][x] |= OPEN;
        stack[top++] = y * COLS + x;
        while (top) {
            const int at = stack[--top], cx = at % COLS, cy = at / COLS;
            opened++;
            if (around(cx, cy, MINE)) continue;
            for (int r = max(cy - 1, 0); r <= min(cy + 1, ROWS - 1); r++) {
                for (int c = max(cx - 1, 0); c <= min(cx + 1, COLS - 1); c++) {
                    if (cell[r][c] & (OPEN | FLAG | MINE)) continue;
                    cell[r][c] |= OPEN;  // marquee avant d'etre empilee : une seule fois
                    stack[top++] = r * COLS + c;
                }
            }
        }
        won = opened == COLS * ROWS - MINES;
    }
};

const char* const FLAG_ART[] = {"...rrk..", ".rrrrk..", "rrrrrk..", ".rrrrk..", ".....k..", ".....k..", "...kkkk.", ".kkkkkkk"};
const char* const FACE_ART[] = {"....kkkkkk....", "..kkyyyyyykk..", ".kyyyyyyyyyyk.", ".kyykkyykkyyk.", "kyyykkyykkyyyk",
                                "kyyyyyyyyyyyyk", "kyyyyyyyyyyyyk", "kyyyyyyyyyyyyk", "kyykyyyyyykyyk", ".kyykkkkkkyyk.",
                                ".kyyyyyyyyyyk.", "..kkyyyyyykk..", "....kkkkkk...."};
const char* const MINE_ART[] = {"...k....", ".k.k.k..", "..kkk...", "kkwkkkk.", "..kkk...", ".k.k.k..", "...k...."};

void drawField(lgfx::LovyanGFX& g, int ox, int oy, const Field& f) {
    const Dye dyes[] = {{'r', RED_}, {'k', INK}, {'y', YELLOW_}, {'w', WHITE_}};
    g.fillRect(ox, oy, 240, 135, rgb(28, 40, 52));
    bevel(g, 2 + ox, 1 + oy, 236, 20, rgb(150, 155, 170), rgb(215, 220, 235), rgb(70, 72, 90));
    char count[8], clock[8];
    snprintf(count, sizeof(count), "%03d", MINES - f.flags);
    snprintf(clock, sizeof(clock), "%03u", unsigned(min<uint32_t>(f.seconds, 999)));
    g.fillRect(8 + ox, 4 + oy, 37, 14, INK);
    text(g, count, 10 + ox, 4 + oy, 2, RED_);
    g.fillRect(195 + ox, 4 + oy, 37, 14, INK);
    text(g, clock, 197 + ox, 4 + oy, 2, RED_);
    sprite(g, 50 + ox, 7 + oy, FLAG_ART, 8, dyes, 4);
    sprite(g, 113 + ox, 4 + oy, FACE_ART, 13, dyes, 4);
    g.fillRect(21 + ox, 22 + oy, 198, 112, rgb(70, 72, 90));
    g.fillRect(23 + ox, 23 + oy, 194, 110, INK);
    static const uint16_t NUMBERS[] = {rgb(70, 150, 255), rgb(80, 220, 90), rgb(255, 80, 70), rgb(190, 110, 255),
                                       rgb(255, 140, 30), rgb(0, 210, 210), WHITE_, rgb(180, 180, 180)};
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            const int x = 24 + c * 12 + ox, y = 24 + r * 12 + oy;
            const uint8_t cell = f.cell[r][c];
            const bool mine = f.lost && (cell & MINE);
            if ((cell & OPEN) || mine) {
                g.fillRect(x, y, 12, 12, rgb(52, 46, 40));
                g.fillRect(x + 1, y + 1, 11, 11, mine ? RED_ : rgb(75, 66, 55));
                if (mine) {
                    sprite(g, x + 2, y + 2, MINE_ART, 7, dyes, 4);
                } else if (const int n = f.around(c, r, MINE)) {
                    const char digit[] = {char('0' + n), 0};
                    text(g, digit, x + 3, y + 2, 1, NUMBERS[n - 1], INK);
                    text(g, digit, x + 4, y + 2, 1, NUMBERS[n - 1]);  // en gras
                }
            } else {
                bevel(g, x, y, 12, 12, rgb(150, 155, 170), rgb(225, 230, 245), rgb(70, 72, 90));
                if (cell & FLAG) sprite(g, x + 2, y + 2, FLAG_ART, 8, dyes, 4);
            }
        }
    }
    const int x = 24 + f.x * 12 + ox, y = 24 + f.y * 12 + oy;  // le curseur : quatre coins
    for (int sx = 0; sx < 2; sx++) {
        for (int sy = 0; sy < 2; sy++) {
            const int cx = sx ? x + 8 : x - 1, cy = sy ? y + 11 : y - 1;
            g.fillRect(cx, cy, 5, 2, YELLOW_);
            g.fillRect(sx ? x + 11 : x - 1, sy ? y + 8 : y - 1, 2, 5, YELLOW_);
        }
    }
}

// ------------------------------------------------------------------ pendu

constexpr int LIVES = 7;
const char* const CLOUD_ART[] = {"......wwww........", "....wwwwwwww.www..", "..wwwwwwwwwwwwwww.", ".wwwwwwwwwwwwwwwww",
                                 "gggggggggggggggggg"};
const char* const HEART_ART[] = {".rr.rr.", "rwrrrrr", "rrrrrrr", ".rrrrr.", "..rrr..", "...r..."};

struct Hang {
    String word, wrong, found;
    bool solved() const {
        for (char c : word) {
            if (found.indexOf(c) < 0) return false;
        }
        return true;
    }
};

void drawHang(lgfx::LovyanGFX& g, int ox, int oy, const Hang& h) {
    static const uint16_t SKY_BANDS[] = {rgb(60, 140, 230), rgb(80, 165, 240), rgb(110, 190, 245), rgb(145, 210, 250),
                                         rgb(180, 228, 252)};
    constexpr uint16_t WOOD_ = rgb(165, 105, 50), LIGHT_ = rgb(215, 155, 90), DARK_ = rgb(100, 60, 30);
    const Dye sky[] = {{'w', WHITE_}, {'g', rgb(190, 215, 240)}, {'r', RED_}};
    for (int i = 0; i < 5; i++) g.fillRect(ox, i * 23 + oy, 240, 23, SKY_BANDS[i]);
    sprite(g, 176 + ox, 98 + oy, CLOUD_ART, 5, sky, 3);
    sprite(g, 96 + ox, 103 + oy, CLOUD_ART, 5, sky, 3);
    g.fillRect(ox, 118 + oy, 240, 17, rgb(130, 85, 45));
    g.fillRect(ox, 115 + oy, 240, 5, rgb(60, 170, 60));
    for (int x = 0; x < 240; x += 4) g.fillRect(x + ox, 112 + (x * 7 / 4) % 3 + oy, 2, 4, rgb(90, 200, 70));
    for (int i = 0; i < 60; i++) g.fillRect((i * 97) % 239 + ox, 122 + (i * 31) % 12 + oy, 2, 1, rgb(95, 60, 30));

    const int parts[][4] = {{8, 108, 62, 8}, {18, 8, 9, 100}, {18, 8, 64, 9}};  // socle, mat, traverse
    for (const auto& p : parts) {
        g.fillRect(p[0] - 1 + ox, p[1] - 1 + oy, p[2] + 2, p[3] + 2, INK);
        g.fillRect(p[0] + ox, p[1] + oy, p[2], p[3], WOOD_);
        g.fillRect(p[0] + ox, p[1] + oy, p[2], 2, LIGHT_);
        g.fillRect(p[0] + ox, p[1] + p[3] - 2 + oy, p[2], 2, DARK_);
    }
    for (int i = 0; i < 20; i++) g.fillRect(27 + i + ox, 36 - i + oy, 4, 4, DARK_);
    for (int y = 17; y < 34; y += 3) g.fillRect(68 + ox, y + oy, 3, 2, rgb(230, 210, 150));

    // Le pendu : une partie par erreur
    const int errors = h.wrong.length();
    constexpr uint16_t SKIN_ = rgb(255, 205, 160), HAIR = rgb(110, 65, 30), SHIRT = rgb(40, 90, 200);
    if (errors > 0) {  // la tete
        g.fillRect(60 + ox, 34 + oy, 19, 18, SKIN_);
        g.fillRect(60 + ox, 34 + oy, 19, 5, HAIR);
        if (errors < LIVES) {
            g.fillRect(64 + ox, 42 + oy, 3, 3, INK);
            g.fillRect(72 + ox, 42 + oy, 3, 3, INK);
        } else {  // les yeux en croix
            for (int eye : {62, 71}) {
                for (int i = 0; i < 5; i++) {
                    g.fillRect(eye + i + ox, 41 + i + oy, 2, 1, INK);
                    g.fillRect(eye + 4 - i + ox, 41 + i + oy, 2, 1, INK);
                }
            }
        }
        g.fillRect(67 + ox, 48 + oy, 5, 2, INK);
    }
    if (errors > 1) {  // le corps, en mariniere
        for (int y = 52; y < 76; y += 4) g.fillRect(61 + ox, y + oy, 17, 4, (y / 4) % 2 ? WHITE_ : SHIRT);
    }
    for (int side = 0; side < 2; side++) {
        const int dir = side ? 1 : -1, from = side ? 78 : 57;
        if (errors > 2 + side) {  // les bras
            g.fillRect(from + ox, 53 + oy, 4, 16, SHIRT);
            g.fillRect(from + ox, 69 + oy, 4, 5, SKIN_);
        }
        if (errors > 4 + side) {  // les jambes
            g.fillRect(69 + dir * 5 - 3 + ox, 76 + oy, 6, 16, rgb(50, 70, 140));
            g.fillRect(69 + dir * 7 - 3 + ox, 92 + oy, 7, 4, INK);
        }
    }

    label(g, "HANGMAN", 130 + ox, 5 + oy, 2, YELLOW_);
    for (int i = 0; i < LIVES; i++) {  // les essais restants
        const Dye heart[] = {{'r', i < LIVES - errors ? RED_ : rgb(90, 110, 140)},
                             {'w', i < LIVES - errors ? WHITE_ : rgb(90, 110, 140)}};
        sprite(g, 172 + (i % 4) * 9 + (i / 4) * 4 + ox, 4 + (i / 4) * 8 + oy, HEART_ART, 6, heart, 2);
    }
    const int n = h.word.length(), step = min(20, 142 / n), left = 96 + (142 - n * step) / 2;
    for (int i = 0; i < n; i++) {  // une planchette par lettre
        const int x = left + i * step + ox;
        bevel(g, x, 34 + oy, step - 1, 24, LIGHT_, rgb(245, 200, 140), DARK_);
        if (h.found.indexOf(h.word[i]) >= 0 || errors >= LIVES) {
            const char one[] = {h.word[i], 0};
            text(g, one, x + (step - 11) / 2, 39 + oy, 2, h.found.indexOf(h.word[i]) >= 0 ? INK : RED_);
        } else {
            g.fillRect(x + 4, 51 + oy, step - 9, 2, DARK_);
        }
    }
    if (errors) {
        bevel(g, 96 + ox, 66 + oy, 142, 30, WOOD_, LIGHT_, DARK_);
        for (int i = 0; i < errors; i++) {
            const int x = 102 + i * 19 + ox;
            const char one[] = {h.wrong[i], 0};
            text(g, one, x, 74 + oy, 2, rgb(255, 190, 180), INK);
            g.drawLine(x - 2, 89 + oy, x + 11, 72 + oy, RED_);
            g.drawLine(x - 1, 89 + oy, x + 12, 72 + oy, RED_);
        }
    }
}

// ------------------------------------------------------------------ mot mystere

constexpr int LETTERS = 5, TRIES = 6;

struct Mystery {
    String word, guess[TRIES], typing;
    uint8_t mark[TRIES][LETTERS] = {};  // 1 : absente, 2 : ailleurs, 3 : bien placee
    uint8_t known[26] = {};             // le meilleur de chaque lettre, pour le clavier
    int count = 0;
    bool won = false;

    void submit() {
        int spare[26] = {};
        for (int i = 0; i < LETTERS; i++) {
            if (typing[i] != word[i]) spare[word[i] - 'A']++;
        }
        for (int i = 0; i < LETTERS; i++) {
            const int k = typing[i] - 'A';
            uint8_t m = 1;
            if (typing[i] == word[i]) m = 3;
            else if (spare[k] > 0) {
                m = 2;
                spare[k]--;
            }
            mark[count][i] = m;
            known[k] = max(known[k], m);
        }
        won = typing == word;
        guess[count++] = typing;
        typing = "";
    }
};

const char* const CHEST_ART[] = {"...kkkkkkkkkk...", "..koooooooooook.", ".koyooooooooyok.", ".koyooooooooyok.", ".kyyyyykkyyyyyk.",
                                 ".koyooykkyooyok.", ".koyooooooooyok.", ".kyyyyyyyyyyyyk.", ".kkkkkkkkkkkkkk."};

// "scan" : pendant la revelation, la lettre du dernier essai en cours de lecture (-1 hors revelation).
// Les suivantes restent sans couleur, sur la grille comme sur le clavier, pour ne rien devoiler
void drawMystery(lgfx::LovyanGFX& g, int ox, int oy, const Mystery& m, int scan = -1) {
    uint8_t known[26] = {};
    for (int r = 0; r < m.count; r++) {
        const int seen = scan >= 0 && r == m.count - 1 ? scan + 1 : LETTERS;
        for (int k = 0; k < seen; k++) {
            uint8_t& best = known[m.guess[r][k] - 'A'];
            best = max(best, m.mark[r][k]);
        }
    }
    for (int y = 0; y < 135; y += 8) {
        for (int x = 0; x < 240; x += 8) g.fillRect(x + ox, y + oy, 8, 8, (x + y) % 16 ? rgb(40, 22, 70) : rgb(48, 28, 82));
    }
    label(g, "MYSTERY", 172 + ox, 6 + oy, 2, YELLOW_);
    struct Look {
        uint16_t face, light, dark;
    };
    static const Look LOOKS[] = {{rgb(30, 18, 55), rgb(100, 80, 140), rgb(100, 80, 140)},
                                 {rgb(90, 90, 115), rgb(140, 140, 165), rgb(45, 45, 65)},
                                 {rgb(235, 180, 0), rgb(255, 235, 110), rgb(150, 100, 0)},
                                 {rgb(50, 180, 70), rgb(130, 240, 130), rgb(20, 100, 40)}};
    for (int r = 0; r < TRIES; r++) {
        const String& word = r < m.count ? m.guess[r] : r == m.count ? m.typing : String();
        for (int k = 0; k < LETTERS; k++) {
            const int x = 6 + k * 19 + ox, y = 11 + r * 19 + oy;
            const bool hidden = scan >= 0 && r == m.count - 1 && k > scan;
            const Look& look = LOOKS[r < m.count && !hidden ? m.mark[r][k] : 0];
            bevel(g, x, y, 18, 18, look.face, look.light, look.dark);
            if (k < int(word.length())) {
                const char one[] = {word[k], 0};
                text(g, one, x + 4, y + 2, 2, WHITE_, INK);
            }
        }
    }
    if (scan >= 0) {  // la lettre lue : un cadre jaune cerne de noir, pose apres toutes les cases
        const int x = 6 + scan * 19 + ox, y = 11 + (m.count - 1) * 19 + oy;
        g.drawRect(x - 2, y - 2, 22, 22, INK);
        g.drawRect(x - 1, y - 1, 20, 20, YELLOW_);
        g.drawRect(x, y, 18, 18, YELLOW_);
        g.drawRect(x + 1, y + 1, 16, 16, INK);
    }
    static const char* const BOARD[] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};  // le clavier du Cardputer
    for (int r = 0; r < 3; r++) {
        for (int k = 0; BOARD[r][k]; k++) {
            const int x = 107 + k * 13 + r * 5 + ox, y = 29 + r * 19 + oy;
            const uint8_t state = known[BOARD[r][k] - 'A'];
            if (state == 0) bevel(g, x, y, 12, 17, rgb(225, 215, 190), PAPER, rgb(140, 125, 100), 1);
            else if (state == 1) bevel(g, x, y, 12, 17, rgb(55, 40, 75), rgb(70, 55, 90), rgb(35, 22, 55), 1);
            else bevel(g, x, y, 12, 17, LOOKS[state].face, LOOKS[state].light, LOOKS[state].dark, 1);
            const char one[] = {BOARD[r][k], 0};
            text(g, one, x + 3, y + 5, 1, state == 0 ? INK : state == 1 ? rgb(130, 115, 150) : WHITE_);
        }
    }
    const Dye chest[] = {{'k', INK}, {'o', rgb(170, 95, 40)}, {'y', YELLOW_}};
    sprite(g, 116 + ox, 96 + oy, CHEST_ART, 9, chest, 3, 2);
    text(g, "?", 150 + ox, 93 + oy, 3, YELLOW_, INK);
    const String tries = String(min(m.count + (scan < 0 ? 1 : 0), TRIES)) + "/" + String(TRIES);
    mid(g, tries.c_str(), 204 + ox, 105 + oy, 2, WHITE_, INK);
}

// La revelation du mot, lettre par lettre, comme au Motus : la case s'encadre et prend sa couleur au
// moment de sa note, differente selon que la lettre est absente, ailleurs ou bien placee
void playMysteryReveal(const Mystery& m) {
    static const int NOTES[] = {0, 220, 440, 880};  // mark : 1 absente, 2 ailleurs, 3 bien placee
    constexpr int GAP_MS = 500;  // entre deux lettres : assez pour bien les distinguer
    const uint8_t* mark = m.mark[m.count - 1];
    for (int i = 0; i < LETTERS; i++) {
        frame([&](lgfx::LovyanGFX& g, int ox, int oy) { drawMystery(g, ox, oy, m, i); });
        M5Cardputer.Speaker.tone(NOTES[mark[i]], mark[i] == 3 ? 70 : 55);
        delay(GAP_MS);
    }
}

// Musique "mot trouve" : des notes montantes puis deux notes tenues, calculees au moment de la jouer. Le son
// reste en memoire tant qu'il joue ; quitter le jeu le coupe
struct Jingle {
    static constexpr uint32_t RATE = 11025;
    static constexpr int SAMPLES = RATE * 1460 / 1000;
    std::unique_ptr<int16_t[]> sound;

    ~Jingle() { stop(); }

    void stop() {
        if (sound) M5Cardputer.Speaker.stop();
        sound.reset();
    }

    void play() {
        stop();
        sound.reset(new (std::nothrow) int16_t[SAMPLES]());
        if (!sound) return;
        static const uint8_t RUN[] = {60, 64, 67, 72, 64, 67, 72, 76, 67, 72, 76, 79};  // notes MIDI
        for (int i = 0; i < 12; i++) add(RUN[i], i * 70, 90);
        add(84, 860, 600);
        add(88, 860, 600);
        M5Cardputer.Speaker.playRaw(sound.get(), SAMPLES, RATE, false);
    }

    // Un son de jeu d'arcade adouci : la note et son troisieme harmonique, qui s'eteignent
    void add(int note, int atMs, int ms) {
        const float turn = 6.2831853f * 440 * powf(2.0f, (note - 69) / 12.0f) / RATE;
        const int start = atMs * RATE / 1000, length = ms * RATE / 1000;
        for (int i = 0; i < length && start + i < SAMPLES; i++) {
            const float fade = min(1.0f, min(i / 40.0f, (length - i) / 200.0f));
            const float value = (sinf(turn * i) + sinf(3 * turn * i) / 4) * expf(-4.0f * i / RATE) * fade;
            sound[start + i] = int16_t(constrain(sound[start + i] + value * GAIN, -32000.0f, 32000.0f));
        }
    }
    static constexpr float GAIN = 8595.0f;
};

// ------------------------------------------------------------------ le compte est bon

constexpr uint32_t NUMBERS_MS = 120000, LETTERS_MS = 45000;  // le temps de reflechir
const char* const GLASS_ART[] = {"wwwwwwwwwww", ".w.......w.", ".wyyyyyyyw.", "..wyyyyyw..", "...wyyyw...", "....wyw....",
                                 "...w.y.w...", "..w..y..w..", ".w..yyy..w.", ".wyyyyyyyw.", "wwwwwwwwwww"};

struct Step {
    long a, b, r;
    char op;
    String text() const { return String(a) + op + String(b) + "=" + String(r); }
};

// La meilleure solution : on essaie toutes les operations sur toutes les paires
struct Solver {
    long target, diff = 1000000;
    Step path[5], found[5];
    int length = 0;

    void run(const long* n, int count, int depth) {
        for (int i = 0; i < count && diff; i++) {
            for (int j = i + 1; j < count && diff; j++) {
                const long a = max(n[i], n[j]), b = min(n[i], n[j]);
                long rest[6];
                int m = 0;
                for (int k = 0; k < count; k++) {
                    if (k != i && k != j) rest[m++] = n[k];
                }
                for (int o = 0; o < 4 && diff; o++) {
                    long r;
                    char op;
                    if (o == 0) r = a + b, op = '+';
                    else if (o == 1) {
                        if (a == b) continue;
                        r = a - b, op = '-';
                    } else if (o == 2) {
                        if (b == 1 || a > 100000 / b) continue;
                        r = a * b, op = 'x';
                    } else {
                        if (b == 1 || a % b) continue;
                        r = a / b, op = '/';
                    }
                    path[depth] = {a, b, r, op};
                    const long d = labs(r - target);
                    if (d < diff) {
                        diff = d;
                        length = depth + 1;
                        for (int k = 0; k < length; k++) found[k] = path[k];
                    }
                    rest[m] = r;
                    if (m) run(rest, m + 1, depth + 1);
                }
            }
        }
    }
};

struct Numbers {
    long target = 0;
    std::vector<long> tiles;
    std::vector<std::vector<long>> before;  // les jetons avant chaque operation, pour l'annuler
    std::vector<Step> steps;
    String typing;
    long closest = 0;
    bool over = false, won = false;

    void deal() {
        std::vector<long> bag = {25, 50, 75, 100};
        for (int i = 1; i <= 10; i++) bag.insert(bag.end(), 2, i);
        for (int i = 0; i < 6; i++) {
            const int at = esp_random() % bag.size();
            tiles.push_back(bag[at]);
            bag.erase(bag.begin() + at);
        }
        target = 101 + esp_random() % 899;
    }

    void note(long value) {
        if (!closest || labs(value - target) < labs(closest - target)) closest = value;
    }

    void submit() {
        int at = 1;
        while (at < int(typing.length()) && isDigit(typing[at])) at++;
        if (at >= int(typing.length()) - 1) return;
        const long a = typing.substring(0, at).toInt(), b = typing.substring(at + 1).toInt();
        const char op = typing[at];
        int ia = -1, ib = -1;
        for (int i = 0; i < int(tiles.size()); i++) {
            if (ia < 0 && tiles[i] == a) ia = i;
            else if (ib < 0 && tiles[i] == b) ib = i;
        }
        if (ia < 0 || ib < 0) return;  // un nombre qu'on n'a pas
        long r = 0;
        if (op == '+') r = a + b;
        else if (op == '-' && a > b) r = a - b;
        else if (op == 'x' && a <= 100000 / max(b, 1L)) r = a * b;
        else if (op == '/' && b && a % b == 0) r = a / b;
        if (r <= 0) return;
        before.push_back(tiles);
        tiles.erase(tiles.begin() + max(ia, ib));
        tiles.erase(tiles.begin() + min(ia, ib));
        tiles.push_back(r);
        steps.push_back({a, b, r, op});
        note(r);
        typing = "";
        if (r == target) over = won = true;
    }

    bool undo() {
        if (steps.empty()) return false;
        tiles = before.back();
        before.pop_back();
        steps.pop_back();
        return true;
    }
};

void studio(lgfx::LovyanGFX& g, int ox, int oy) {
    g.fillRect(ox, oy, 240, 135, rgb(18, 28, 80));
    for (int y = 0; y < 80; y++) {  // les projecteurs
        g.fillRect(ox, y + oy, 6 + y / 2, 1, rgb(28, 44, 115));
        g.fillRect(234 - y / 2 + ox, y + oy, 6 + y / 2, 1, rgb(28, 44, 115));
    }
    for (int x = 6; x < 240; x += 12) g.fillRect(x + ox, 1 + oy, 3, 3, (x / 12) % 2 ? YELLOW_ : rgb(150, 110, 30));
}

// Une operation au tableau, reduite si elle est trop longue
void chalk(lgfx::LovyanGFX& g, const String& s, int slot, int ox, int oy, uint16_t ink) {
    const int x = (slot / 3 ? 130 : 10) + ox, y = 84 + (slot % 3) * 16 + oy;
    const int k = width(s.c_str(), 2) <= 108 ? 2 : 1;
    text(g, s.c_str(), x, y + (2 - k) * 3, k, ink);
}

void drawNumbers(lgfx::LovyanGFX& g, int ox, int oy, const Numbers& n, int seconds, const Solver* solution) {
    studio(g, ox, oy);
    bevel(g, 66 + ox, 6 + oy, 108, 43, INK, YELLOW_, rgb(160, 110, 20), 3);
    mid(g, String(n.target).c_str(), 120 + ox, 10 + oy, 5, YELLOW_, rgb(130, 80, 0));
    const Dye glass[] = {{'w', WHITE_}, {'y', YELLOW_}};
    sprite(g, 190 + ox, 10 + oy, GLASS_ART, 11, glass, 2, 2);
    char clock[8];
    snprintf(clock, sizeof(clock), "%d:%02d", seconds / 60, seconds % 60);
    mid(g, clock, 201 + ox, 35 + oy, 1, WHITE_);
    if (n.closest) {  // le resultat le plus proche obtenu
        const String best = "=" + String(n.closest);
        mid(g, best.c_str(), 33 + ox, 22 + oy, width(best.c_str(), 2) <= 60 ? 2 : 1, n.won ? GREEN_ : WHITE_);
    }
    for (int i = 0; i < int(n.tiles.size()); i++) {
        const int x = 4 + i * 39 + ox;
        bevel(g, x, 53 + oy, 37, 22, rgb(50, 110, 230), rgb(150, 200, 255), rgb(20, 50, 130));
        const String v(n.tiles[i]);
        const int k = width(v.c_str(), 2) <= 34 ? 2 : 1;
        mid(g, v.c_str(), x + 19, 57 + oy + (2 - k) * 3, k, WHITE_, INK);
    }
    bevel(g, 2 + ox, 78 + oy, 236, 56, rgb(30, 85, 60), rgb(200, 140, 80), rgb(110, 70, 35), 4);
    if (solution) {  // la solution, a la craie jaune
        for (int i = 0; i < solution->length; i++) chalk(g, solution->found[i].text(), i, ox, oy, YELLOW_);
    } else {
        for (int i = 0; i < int(n.steps.size()); i++) chalk(g, n.steps[i].text(), i, ox, oy, PAPER);
        chalk(g, n.typing + "_", n.steps.size(), ox, oy, YELLOW_);
    }
    if (n.won) label(g, "You win !", 180 + ox, 116 + oy, 2, GREEN_);
}

// ------------------------------------------------------------------ des lettres

constexpr int DRAWN = 9;

struct Letters {
    String pool, word;
    bool over = false;

    // Tirage selon la frequence des lettres dans la langue, avec de quoi faire des mots
    void deal() {
        static const char* const BAGS[I18n::COUNT] = {
            "AAAAAAAABCCDDDEEEEEEEEEEEEFFGGHHHHHIIIIIIIKLLLLMMNNNNNNOOOOOOOPPRRRRRRSSSSSSTTTTTTTTUUUVWWYY",
            "AAAAAAABCCCDDDEEEEEEEEEEEEEEFGGHIIIIIIIJLLLLLMMMNNNNNNOOOOOPPQRRRRRRSSSSSSSTTTTTTUUUUUUVXZ",
            "AAAAAAAAAAAABCCCCDDDDDEEEEEEEEEEEEFGHIIIIIIJLLLLLMMMNNNNNNOOOOOOOOPPQRRRRRRSSSSSSSTTTTUUUVZ",
            "AAAAABBCCCDDDDEEEEEEEEEEEEEEEEEFFGGGHHHHIIIIIIIKLLLMMMNNNNNNNNNOOOPRRRRRRSSSSSSTTTTTTUUUUWZ",
            "AAAAAAAAAAAABCDEEEEFGGHHHHHIIIIIIIIIJJKKKKKKKMMMMNNNNNNOOOOOOOORRRRSSSSSTTTTTUUUUUUUWYYZ"};
        const char* bag = BAGS[I18n::lang()];
        const int size = strlen(bag);
        int vowels = 0;
        do {
            pool = "";
            vowels = 0;
            for (int i = 0; i < DRAWN; i++) {
                const char c = bag[esp_random() % size];
                pool += c;
                vowels += strchr("AEIOUY", c) != nullptr;
            }
        } while (vowels < 3 || vowels > 5);
    }

    // Les lettres du tirage deja prises par le mot : un bit par jeton
    int used() const {
        int mask = 0;
        for (char c : word) {
            for (int i = 0; i < DRAWN; i++) {
                if (!(mask & (1 << i)) && pool[i] == c) {
                    mask |= 1 << i;
                    break;
                }
            }
        }
        return mask;
    }

    void type(char c) {
        const int mask = used();
        for (int i = 0; i < DRAWN; i++) {
            if (!(mask & (1 << i)) && pool[i] == c) {
                word += c;
                return;
            }
        }
    }
};

void table(lgfx::LovyanGFX& g, int ox, int oy) {
    for (int i = 0; i < 9; i++) {  // les planches
        g.fillRect(ox, i * 15 + oy, 240, 15, i % 2 ? rgb(120, 75, 40) : rgb(135, 85, 45));
        g.fillRect(ox, i * 15 + 14 + oy, 240, 1, rgb(85, 50, 25));
        for (int k = 0; k < 5; k++) g.fillRect((i * 53 + k * 89) % 224 + ox, i * 15 + 3 + (i + k * 3) % 8 + oy, 6 + (k * 5) % 10, 1, rgb(100, 62, 32));
    }
}

void drawLetters(lgfx::LovyanGFX& g, int ox, int oy, const Letters& l, int seconds) {
    table(g, ox, oy);
    label(g, "LETTERS", 112 + ox, 6 + oy, 2, YELLOW_);
    const Dye glass[] = {{'w', WHITE_}, {'y', YELLOW_}};
    sprite(g, 208 + ox, 4 + oy, GLASS_ART, 11, glass, 2);
    mid(g, String(seconds).c_str(), 229 + ox, 7 + oy, 1, WHITE_, INK);
    const int mask = l.used();
    for (int i = 0; i < DRAWN; i++) {
        const int x = 4 + i * 26 + ox;
        const bool taken = mask & (1 << i);
        g.fillRect(x + 2, 32 + oy, 24, 30, rgb(70, 40, 20));
        bevel(g, x, 28 + oy, 24, 30, taken ? rgb(150, 120, 80) : rgb(240, 210, 140), taken ? rgb(175, 145, 105) : rgb(255, 240, 195),
              rgb(120, 90, 50), 3);
        const char one[] = {l.pool[i], 0};
        text(g, one, x + 5, 32 + oy, 3, taken ? rgb(110, 85, 55) : INK);
    }
    bevel(g, 2 + ox, 62 + oy, 236, 8, rgb(170, 110, 55), rgb(220, 160, 95), rgb(80, 45, 22));
    for (int i = 0; i < DRAWN; i++) {
        const int x = 4 + i * 26 + ox;
        g.fillRect(x, 78 + oy, 24, 24, rgb(70, 40, 20));
        g.fillRect(x + 2, 80 + oy, 20, 20, rgb(95, 58, 30));
        if (i < int(l.word.length())) {
            bevel(g, x, 76 + oy, 24, 24, rgb(255, 225, 90), rgb(255, 250, 180), rgb(180, 130, 20), 3);
            const char one[] = {l.word[i], 0};
            text(g, one, x + 7, 81 + oy, 2, INK);
        }
    }
    bevel(g, 58 + ox, 108 + oy, 124, 22, rgb(40, 150, 60), rgb(130, 230, 130), rgb(20, 90, 40));
    String count = String(l.word.length()) + " ";
    String unit = tr("letters");
    unit.toUpperCase();
    if (I18n::lang() == I18n::JA) unit = "";
    count += unit;
    const int k = width(count.c_str(), 2) <= 118 ? 2 : 1;
    mid(g, count.c_str(), 120 + ox, 112 + oy + (2 - k) * 3, k, WHITE_, INK);
}

int secondsLeft(uint32_t start, uint32_t duration) {
    const uint32_t gone = millis() - start;
    return gone >= duration ? 0 : (duration - gone + 999) / 1000;
}

// Faux : on quitte l'application
bool playNumbers() {
    static const char* const HELP[] = {"Reach the number in 2 min", "Type 25x4 then Enter", "+ - x / : operations",
                                       "Del : erase / undo", "Enter at the end : again", "Esc : quit"};
    Numbers n;
    n.deal();
    Solver solver;
    bool solved = false;
    uint32_t start = millis();
    int shown = -1, left = NUMBERS_MS / 1000;
    for (;;) {
        if (!n.over) left = secondsLeft(start, NUMBERS_MS);
        if (!n.over && left == 0) n.over = true;
        if (n.over && !n.won && !solved) {  // temps ecoule : chercher la solution
            const std::vector<long>& first = n.before.empty() ? n.tiles : n.before.front();
            long values[6];
            for (int i = 0; i < 6; i++) values[i] = first[i];
            solver.target = n.target;
            solver.run(values, 6, 0);
            solved = true;
            shown = -1;
        }
        if (left != shown) {
            // Rien d'autre n'a change que le temps : le haut suffit
            const int bottom = shown < 0 || n.over ? 135 : 45;
            shown = left;
            frame([&](lgfx::LovyanGFX& g, int ox, int oy) { drawNumbers(g, ox, oy, n, left, solved ? &solver : nullptr); }, bottom);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) {
            if (n.over) return true;
            n.submit();
            shown = -1;
        }
        if (keys.del) {
            if (!n.over && n.typing.length()) n.typing.remove(n.typing.length() - 1);
            else if (n.over || !n.undo()) return false;
            shown = -1;
        }
        for (char c : keys.word) {
            if (Player::isEscape(c)) return false;
            if (c == CardputerWifi::HELP_KEY) {
                const uint32_t paused = millis();
                if (!help(HELP, 6)) return false;
                start += millis() - paused;
                shown = -1;
                continue;
            }
            const char op = (c == '+' || c == '=') ? '+' : c == '-' ? '-' : (c == 'x' || c == 'X' || c == '*') ? 'x' : c == '/' ? '/' : 0;
            if (n.over || n.typing.length() >= 13) continue;
            if (isDigit(c) || (op && n.typing.length() && isDigit(n.typing[n.typing.length() - 1]))) {
                n.typing += op ? op : c;
                shown = -1;
            }
        }
        delay(10);
    }
}

bool playLetters() {
    static const char* const HELP[] = {"Longest word in 45 s", "Type the word", "Enter : confirm",
                                       "No dictionary : be honest", "Enter at the end : again", "Esc : quit"};
    Letters l;
    l.deal();
    uint32_t start = millis();
    int shown = -1, left = LETTERS_MS / 1000;
    for (;;) {
        if (!l.over) left = secondsLeft(start, LETTERS_MS);
        if (!l.over && left == 0) l.over = true, shown = -1;
        if (left != shown) {
            const int bottom = shown < 0 || l.over ? 135 : 27;
            shown = left;
            frame([&](lgfx::LovyanGFX& g, int ox, int oy) {
                drawLetters(g, ox, oy, l, left);
                if (l.over) banner(g, ox, oy, "Your word", String(l.word.length()) + " : " + l.word, l.word.length() > 0);
            }, bottom);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) {
            if (l.over) return true;
            l.over = true;
            shown = -1;
        }
        if (keys.del) {
            if (l.over || !l.word.length()) return false;
            l.word.remove(l.word.length() - 1);
            shown = -1;
        }
        for (char c : keys.word) {
            if (Player::isEscape(c)) return false;
            if (c == CardputerWifi::HELP_KEY) {
                const uint32_t paused = millis();
                if (!help(HELP, 6)) return false;
                start += millis() - paused;
                shown = -1;
            } else if (!l.over && letter(c)) {
                l.type(letter(c));
                shown = -1;
            }
        }
        delay(10);
    }
}

}  // namespace

void runMinesweeper() {
    Widgets::openApp();
    static const char* const HELP[] = {"; , . / : move", "Enter : reveal", "F : flag", "The first move is safe",
                                       "Del / Esc : quit"};
    Field f;
    bool dirty = true;
    for (;;) {
        bool tick = false;
        if (f.laid && !f.lost && !f.won && f.seconds != (millis() - f.start) / 1000) {
            f.seconds = (millis() - f.start) / 1000;
            tick = true;
        }
        if (tick && !dirty) frame([&](lgfx::LovyanGFX& g, int ox, int oy) { drawField(g, ox, oy, f); }, 21);
        if (dirty) {
            frame([&](lgfx::LovyanGFX& g, int ox, int oy) {
                drawField(g, ox, oy, f);
                if (f.won) banner(g, ox, oy, "You win !", String(f.seconds) + " S", true);
            });
            dirty = false;
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (Game::leaving(keys)) return;
        const bool over = f.lost || f.won;
        if (keys.enter) {
            dirty = true;
            if (over) {
                f = Field();
            } else {
                f.reveal();
                if (f.lost) {
                    frame([&](lgfx::LovyanGFX& g, int ox, int oy) { drawField(g, ox, oy, f); });
                    delay(500);
                    Game::Canvas canvas;  // la meme explosion que PassBomb
                    if (canvas.ok) Game::bang(canvas);
                }
            }
        }
        for (char c : keys.word) {
            dirty = true;
            if (c == CardputerWifi::HELP_KEY) {
                const uint32_t paused = millis();
                if (!help(HELP, 5)) return;
                f.start += millis() - paused;
            } else if (over) {
                continue;
            } else if (c == ';') f.y = (f.y + ROWS - 1) % ROWS;
            else if (c == '.') f.y = (f.y + 1) % ROWS;
            else if (c == ',') f.x = (f.x + COLS - 1) % COLS;
            else if (c == '/') f.x = (f.x + 1) % COLS;
            else if ((c == 'f' || c == 'F') && !(f.cell[f.y][f.x] & OPEN)) {
                f.cell[f.y][f.x] ^= FLAG;
                f.flags += f.cell[f.y][f.x] & FLAG ? 1 : -1;
            }
        }
        delay(10);
    }
}

void runHangman() {
    Widgets::openApp();
    static const char* const HELP[] = {"Find the hidden word", "Type the letters", "7 mistakes at most",
                                       "Enter at the end : again", "Del / Esc : quit"};
    for (;;) {
        Hang h;
        h.word = randomWord("hangman");
        if (!h.word.length()) return;
        bool dirty = true, again = false;
        while (!again) {
            const bool won = h.solved(), over = won || h.wrong.length() >= LIVES;
            if (dirty) {
                frame([&](lgfx::LovyanGFX& g, int ox, int oy) {
                    drawHang(g, ox, oy, h);
                    if (won) banner(g, ox, oy, "You win !", h.word, true);
                });
                dirty = false;
            }
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (Game::leaving(keys)) return;
            if (keys.enter && over) again = true;
            for (char c : keys.word) {
                if (c == CardputerWifi::HELP_KEY) {
                    if (!help(HELP, 5)) return;
                    dirty = true;
                } else if (const char up = over ? 0 : letter(c)) {
                    if (h.wrong.indexOf(up) >= 0 || h.found.indexOf(up) >= 0) continue;
                    if (h.word.indexOf(up) >= 0) h.found += up;
                    else h.wrong += up;
                    dirty = true;
                }
            }
            delay(10);
        }
    }
}

void runMysteryWord() {
    Widgets::openApp();
    static const char* const HELP[] = {"Find the word of 5 letters", "Enter : confirm", "Green : right place",
                                       "Yellow : elsewhere", "Del : erase", "Esc : quit"};
    Jingle jingle;
    for (;;) {
        jingle.stop();
        Mystery m;
        m.word = randomWord("mystery");
        if (m.word.length() != LETTERS) return;
        bool dirty = true, again = false;
        while (!again) {
            const bool over = m.won || m.count >= TRIES;
            if (dirty) {
                frame([&](lgfx::LovyanGFX& g, int ox, int oy) {
                    drawMystery(g, ox, oy, m);
                    if (over) banner(g, ox, oy, m.won ? "You win !" : "Lost !", m.word, m.won);
                });
                dirty = false;
            }
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (keys.enter) {
                if (over) again = true;
                else if (m.typing.length() == LETTERS) {
                    m.submit();
                    playMysteryReveal(m);
                    if (m.won) jingle.play();
                    dirty = true;
                }
            }
            if (keys.del) {
                if (over || !m.typing.length()) return;
                m.typing.remove(m.typing.length() - 1);
                dirty = true;
            }
            for (char c : keys.word) {
                if (Player::isEscape(c)) return;
                if (c == CardputerWifi::HELP_KEY) {
                    if (!help(HELP, 6)) return;
                    dirty = true;
                } else if (!over && letter(c) && m.typing.length() < LETTERS) {
                    m.typing += letter(c);
                    dirty = true;
                }
            }
            delay(10);
        }
    }
}

void runNumbersLetters() {
    Widgets::openApp();
    static const char* const HELP[] = {", / : choose the game", "Enter : start", "Del / Esc : quit"};
    int choice = 0;
    for (;;) {
        bool dirty = true, start = false;
        while (!start) {
            if (dirty) {
                frame([&](lgfx::LovyanGFX& g, int ox, int oy) {
                    studio(g, ox, oy);
                    for (int i = 0; i < 2; i++) {
                        const int x = 8 + i * 116 + ox;
                        const bool on = i == choice;
                        bevel(g, x, 30 + oy, 108, 76, on ? rgb(50, 110, 230) : rgb(30, 50, 110),
                              on ? YELLOW_ : rgb(80, 110, 180), on ? rgb(170, 120, 20) : rgb(15, 25, 70), 3);
                        mid(g, i ? "ABC" : "123", x + 54, 45 + oy, 4, on ? WHITE_ : rgb(150, 170, 220), INK);
                        label(g, i ? "LETTERS" : "NUMBERS", x + 54, 85 + oy, I18n::lang() == I18n::DE ? 1 : 2,
                              on ? YELLOW_ : rgb(150, 170, 220));
                    }
                });
                dirty = false;
            }
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (Game::leaving(keys)) return;
            if (keys.enter) start = true;
            for (char c : keys.word) {
                if (c == ',' || c == '/') choice = c == '/', dirty = true;
                else if (c == CardputerWifi::HELP_KEY) {
                    if (!help(HELP, 3)) return;
                    dirty = true;
                }
            }
            delay(10);
        }
        // Rejouer tant qu'on le demande, puis retour au menu
        while (choice ? playLetters() : playNumbers()) {
        }
        return;
    }
}
