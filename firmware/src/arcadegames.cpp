// Casse-briques, duel de reflexes et pluie de mots.
#include <math.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <vector>

#include "apps.h"
#include "game.h"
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

struct Falling {
    const char* word;
    float x, y;
};

void banner(const String& text, uint16_t ink, const String& score) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setFont(&Fonts::bold12);
    lcd.setTextColor(ink);
    lcd.drawCentreString(tr(text.c_str()), 120, 50);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(score, 120, 92);
    lcd.setTextColor(DARKGREY);
    lcd.drawString("Ctrl", 4, 119);
    lcd.drawRightString(tr("Space"), 236, 119);
}

}  // namespace

void runBricks() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Brick Breaker");
    static const char* const RULES[] = {"Ctrl or Left : go left", "Space or Right : go right", "The first one launches.",
                                        "Or tilt, then Enter.     3 balls."};
    if (!intro("BRICK BREAKER", RULES, 4)) return;
    constexpr int COLS = 10, ROWS = 4, PADDLE = 40;
    for (;;) {
        bool brick[ROWS][COLS];
        int lives = 3, level = 1, score = 0, left = 0;
        float pad = 100, x = 0, y = 0, vx = 0, vy = 0, zx = 0, zy = 0;
        bool held = true;  // une touche deja enfoncee ne lance rien
        bool served = false, built = false;
        uint32_t last = micros();
        slope(zx, zy);
        while (lives) {
            if (!built) {
                for (auto& row : brick) {
                    for (bool& b : row) b = true;
                }
                left = ROWS * COLS;
                built = true;
                served = false;
            }
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (leaving(keys)) return;
            const float dt = min(0.03f, (micros() - last) / 1e6f);
            last = micros();
            // Touches maintenues, sinon l'inclinaison
            auto& keyboard = M5Cardputer.Keyboard;
            const bool toLeft = keyboard.keysState().ctrl || keyboard.isKeyPressed(',');
            const bool toRight = keyboard.keysState().space || keyboard.isKeyPressed('/');
            float move = int(toRight) - int(toLeft);
            const bool pressed = (toLeft || toRight) && !held;  // un nouvel appui lance la balle
            held = toLeft || toRight;
            float sx = zx, sy = zy;
            slope(sx, sy);
            // Une touche enfoncee l'emporte ; sinon l'inclinaison, avec une marge pour que la raquette ne derive pas
            const float lean = sx - zx;
            if (!toLeft && !toRight && fabsf(lean) > 5) move = constrain((lean - copysignf(5, lean)) / 14, -1.0f, 1.0f);
            pad = constrain(pad + move * 210 * dt, 0.0f, 240.0f - PADDLE);
            if (!served) {
                x = pad + PADDLE / 2;
                y = 119;
                if (keys.enter || pressed) {
                    served = true;
                    vx = (move ? move > 0 : esp_random() % 2) ? 60 : -60;  // du cote de la touche
                    vy = -(95 + level * 12);
                }
            } else {
                x += vx * dt;
                y += vy * dt;
                if (x < 2 || x > 237) {
                    vx = -vx;
                    x = constrain(x, 2.0f, 237.0f);
                }
                if (y < 16) {
                    vy = fabsf(vy);
                }
                if (vy > 0 && y >= 120 && y < 126 && x >= pad - 3 && x <= pad + PADDLE + 3) {
                    vy = -fabsf(vy);
                    vx = (x - pad - PADDLE / 2) * 6;  // l'angle depend de l'endroit touche
                    beep(600, 20);
                }
                const int c = x / 24, r = (int(y) - 18) / 9;
                if (y >= 18 && r < ROWS && c < COLS && brick[r][c]) {
                    brick[r][c] = false;
                    vy = -vy;
                    score += 10;
                    beep(900 + r * 150, 25);
                    if (!--left) {
                        level++;
                        built = false;
                    }
                }
                if (y > 135) {
                    lives--;
                    served = false;
                    beep(180, 300);
                }
            }
            g.fillScreen(BACK);
            g.setTextColor(LIGHT);
            g.drawString(String(tr("Score")) + " : " + String(score), 4, 0);
            g.drawRightString(String(tr("Balls")) + " : " + String(lives), 236, 0);
            for (int r = 0; r < ROWS; r++) {
                for (int c = 0; c < COLS; c++) {
                    if (brick[r][c]) g.fillRect(c * 24 + 1, 18 + r * 9, 22, 7, r % 2 ? SKY : THEME);
                }
            }
            g.fillRoundRect(pad, 122, PADDLE, 5, 2, LIGHT);
            g.fillCircle(x, y, 2, SUN);
            if (!served) g.drawCentreString(tr("Left or Right : Launch"), 120, 80);
            g.show();
            delay(5);
        }
        if (!again("Game over", String(tr("Score")) + " : " + String(score), String(tr("Best")) + " : " + String(best("brickBest", score)))) return;
    }
}

void runReflexDuel() {
    Widgets::openApp();
    static const char* const RULES[] = {"Two players, one key each :", "Left : Ctrl    Right : Space",
                                        "Press first when GO appears.", "Too early : point for the other.",
                                        "5 points win."};
    if (!intro("REFLEX DUEL", RULES, 5)) return;
    for (;;) {
        int points[2] = {0, 0};
        while (points[0] < 5 && points[1] < 5) {
            const String score = String(points[0]) + "  -  " + String(points[1]);
            banner("Get ready...", Player::color(), score);
            // Les deux touches doivent etre lachees avant de repartir
            CardputerWifi::Keys keys;
            do {
                keys = CardputerWifi::readKeys();
                if (leaving(keys)) return;
                delay(10);
            } while (M5Cardputer.Keyboard.keysState().ctrl || M5Cardputer.Keyboard.keysState().space);
            const uint32_t start = millis(), go = 1500 + esp_random() % 3500;
            bool shown = false;
            int winner = -1;
            bool early = false;
            while (winner < 0) {
                if (leaving(CardputerWifi::readKeys())) return;
                const bool a = M5Cardputer.Keyboard.keysState().ctrl, b = M5Cardputer.Keyboard.keysState().space;
                if (!shown && millis() - start >= go) {
                    shown = true;
                    banner("GO !", GREEN, score);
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
                banner("Tie !", YELLOW, score);
            } else {
                points[winner]++;
                beep(early ? 200 : 1200, 200);
                banner(early ? N_("Too early !") : winner ? N_("Space wins") : N_("Ctrl wins"), early ? RED : Player::color(),
                       String(points[0]) + "  -  " + String(points[1]));
            }
            if (!wait(1400)) return;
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
    for (;;) {
        std::vector<Falling> words;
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
            if (int32_t(millis() - next) > 0 || words.empty()) {
                const auto& list = WORD_LISTS[I18n::lang()];
                const char* word = list.words[esp_random() % list.count];
                words.push_back({word, float(4 + esp_random() % (228 - strlen(word) * 8)), 0});
                next = millis() + max(1100, 2800 - score * 45);
            }
            for (size_t i = 0; i < words.size();) {
                words[i].y += (11 + score * 0.5f) * dt;
                if (typed == words[i].word) {
                    words.erase(words.begin() + i);
                    typed = "";
                    score++;
                    beep(1400, 40);
                } else if (words[i].y > 100) {
                    words.erase(words.begin() + i);
                    lives--;
                    beep(180, 200);
                } else {
                    i++;
                }
            }
            g.fillScreen(BACK);
            for (const Falling& f : words) {
                const bool started = typed.length() && String(f.word).startsWith(typed);
                g.setTextColor(started ? SUN : LIGHT);
                g.drawString(f.word, f.x, f.y);
            }
            g.drawFastHLine(0, 117, 240, BAD);
            g.setTextColor(THEME);
            g.drawString("> " + typed, 4, 119);
            g.setTextColor(GREY);
            g.drawRightString(String(score) + "   " + tr("lives") + " : " + String(lives), 236, 119);
            g.show();
            delay(10);
        }
        if (!again("Game over", String(tr("Words")) + " : " + String(score), String(tr("Best")) + " : " + String(best("rainBest", score)))) return;
    }
}
