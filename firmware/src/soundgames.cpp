// Echo (suite a repeter, en couleurs ou en lettres) et Vocalize (chanter des notes).
#include <math.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <algorithm>
#include <memory>
#include <vector>

#include "apps.h"
#include "game.h"
#include "pitch.h"
#include "pixelfont.h"
#include "player.h"
#include "widgets.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

using namespace Game;

namespace {

// --------------------------------------------------------------------- Echo

// Au repos un aplat soutenu, declenchee un aplat clair. La palette n'a que 16 encres : une par case au repos, et une
// seule pour la case allumee, recoloree a chaque image (il n'y en a jamais deux)
constexpr uint8_t REST = 11, SHINE = 15;  // REST + case
constexpr uint16_t SHADES[] = {0xD000, 0xFC10, 0x0600, 0x9FF3, 0x2C78, 0xAF5F, 0xD680, 0xFFF4};
constexpr int TONES[] = {392, 494, 587, 784};
constexpr char PAD_KEYS[] = "dfgh";
constexpr uint32_t BURST = 260;  // duree de l'animation d'une case, en ms

// Les quatre cases en pixel art ; "lit" : celle qu'on vient de declencher (-1 : aucune), "age" : depuis quand
void drawPads(Canvas& g, int lit, uint32_t age, const String& note) {
    if (lit >= 0) g.setPaletteColor(SHINE, SHADES[2 * lit + 1]);
    g.fillScreen(BACK);
    Pixels::centred(g, "ECHO", 6, 3, THEME);
    for (int i = 0; i < 4; i++) {
        const bool on = i == lit;
        const uint8_t ink = on ? SHINE : REST + i;
        const int x = 6 + i * 58, y = on ? 42 : 36, h = 62;  // enfoncee, la case descend
        if (!on) g.fillRect(x + 4, y + h, 46, 6, GREY);      // l'epaisseur du bouton
        if (on) {  // un liseret blanc
            g.fillRect(x + 1, y - 3, 52, h + 6, LIGHT);
            g.fillRect(x - 3, y + 1, 60, h - 2, LIGHT);
        }
        g.fillRect(x + 4, y, 46, h, ink);
        g.fillRect(x, y + 4, 54, h - 8, ink);
        Pixels::letter(g, toupper(PAD_KEYS[i]), x + 15, y + 13, 5, BACK);
        if (!on) continue;
        const int far = 6 + age * 22 / BURST;  // des eclats qui s'ecartent
        for (int k = 0; k < 8; k++) {
            const float a = k * PI / 4 + PI / 8;
            const int px = x + 27 + cosf(a) * (26 + far * 0.6f), py = y + 31 + sinf(a) * (30 + far * 0.6f);
            g.fillRect(px - 2, py - 2, 4, 4, k % 2 ? LIGHT : ink);
        }
    }
    g.setTextColor(GREY);
    g.drawCentreString(note, 120, 116);
    g.show();
}

void drawLetter(char letter, const String& note) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillRect(0, 24, 240, 111, BLACK);
    lcd.setFont(&Fonts::bold24);
    lcd.setTextColor(Player::color());
    lcd.drawCentreString(String(letter), 120, 45);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(note, 120, 116);
}

// Un element de la suite : sa case ou sa lettre s'allume avec son son
void flash(Canvas& g, bool letters, char item, int ms, const String& note) {
    if (letters) {
        drawLetter(item, note);
        beep(300 + (item - 'A') * 30, ms);
        delay(ms);
        drawLetter(' ', note);
        return;
    }
    beep(TONES[int(item)], ms);
    const uint32_t start = millis();
    for (uint32_t age = 0; age < uint32_t(ms); age = millis() - start) {
        drawPads(g, item, min(age, BURST), note);
        delay(15);
    }
    drawPads(g, -1, 0, note);
}

// ----------------------------------------------------------------- Vocalize

constexpr int MOST = 8, RATE = 16000, BLOCK = 1024;
constexpr uint32_t NOTE_MS = 1500;   // temps donne a chaque note de la suite
constexpr uint32_t SETTLE_MS = 400;  // debut de note non compte : la voix change de hauteur
const char* const SHARPS[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const char* const FLATS[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
constexpr int NATURALS[] = {0, 2, 4, 5, 7, 9, 11};
constexpr int PLAIN_NOTES[] = {1, 3, 5};  // nombre de notes propose pour chaque niveau

float frequency(int note) { return 261.63f * powf(2.0f, note / 12.0f); }

void card(const String& title, const String& big, const String& note, uint16_t ink) {
    auto& lcd = M5Cardputer.Display;
    lcd.fillScreen(BLACK);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(tr(title.c_str()), 120, 6);
    lcd.setFont(&Fonts::bold24);
    lcd.setTextColor(ink);
    lcd.drawCentreString(big, 120, 40);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr(note.c_str()), 120, 100);
}

// Niveau (gauche / droite) et nombre de notes (haut / bas) ; false si on part
bool chooseSinging(Canvas& g, int& level, int& count) {
    static const char* const NAMES[] = {N_("Easy"), N_("Medium"), N_("Hard")};
    static const uint8_t INKS[] = {GOOD, SUN, BAD};
    for (;;) {
        const bool custom = count != PLAIN_NOTES[level];
        g.fillScreen(BACK);
        Pixels::centred(g, "VOCALIZE", 4, 3, THEME);
        for (int i = 0; i < 3; i++) {
            const int x = 4 + i * 79;
            g.fillRoundRect(x, 32, 74, 22, 4, i == level ? INKS[i] : GREY);
            g.fillRoundRect(x + 2, 34, 70, 18, 3, i == level ? INKS[i] : BACK);
            g.setTextColor(i == level ? BACK : LIGHT);
            g.drawCentreString(tr(NAMES[i]), x + 37, 35);
        }
        g.fillTriangle(120, 58, 111, 66, 129, 66, LIGHT);
        g.fillTriangle(120, 116, 111, 108, 129, 108, LIGHT);
        Pixels::centred(g, String(count).c_str(), 73, 4, custom ? THEME : INKS[level]);
        g.setTextColor(LIGHT);
        g.drawString(tr("Notes"), 140, 79);
        if (custom) {
            g.setTextColor(THEME);
            g.drawRightString(tr("Custom"), 100, 79);
        }
        g.setTextColor(GREY);
        g.drawCentreString(tr(level < 2 ? N_("No sharps nor flats") : N_("All the notes")), 120, 119);
        g.show();
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys)) return false;
        help(keys);
        if (keys.enter) return true;
        for (char c : keys.word) {
            if (c == ';' && count < MOST) count++;
            else if (c == '.' && count > 1) count--;
            else if (c == ',' || c == '/') {  // un autre niveau : son nombre de notes, sauf s'il a ete choisi
                level = (level + (c == ',' ? 2 : 1)) % 3;
                if (!custom) count = PLAIN_NOTES[level];
            }
        }
        delay(15);
    }
}

// La suite a chanter, d'une seule traite
struct Tune {
    int count;
    int note[MOST];
    String name[MOST];
};

struct Sung {
    uint32_t at;  // ms depuis le debut de la prise
    float away;   // ecart en demi-tons avec la note attendue a cet instant
};

// Les reperes en escalier : une case par note, chacune a sa hauteur (Do en bas, Si en haut), et les
// points chantes par rapport au repere de leur case. "current" : la note attendue (-1 : aucune)
constexpr int STAIR_LEFT = 14, STAIR_RIGHT = 238;

float columnWidth(const Tune& tune) { return float(STAIR_RIGHT - STAIR_LEFT) / tune.count; }
int columnX(const Tune& tune, int i) { return STAIR_LEFT + int(i * columnWidth(tune)); }
float stairY(float semitones) { return 99 - semitones * 5.9f; }

void drawStairs(Canvas& g, const String& title, const Tune& tune, const std::vector<Sung>& trace, int current) {
    g.fillScreen(BACK);
    g.setTextColor(LIGHT);
    g.drawString(title, 4, 0);
    const int width = columnWidth(tune);
    for (int i = 0; i < tune.count; i++) {
        const int x = columnX(tune, i), y = stairY(tune.note[i]);
        if (i) {
            for (int dot = 18; dot < 110; dot += 5) g.drawPixel(x, dot, GREY);
        }
        g.fillRect(x + 2, y - 4, width - 4, 9, REST);  // juste
        g.fillRect(x + 2, y, width - 4, 1, current < 0 || i == current ? LIGHT : GREY);
        g.setTextColor(i == current ? THEME : LIGHT);
        g.drawCentreString(tune.name[i], x + width / 2, 15);
    }
    for (const Sung& point : trace) {
        const int i = min(int(point.at / NOTE_MS), tune.count - 1);
        const float away = constrain(point.away, -3.0f, 3.0f);
        const int dot = width > 60 ? 5 : 3;
        const int x = columnX(tune, i) + 3 + int(point.at - i * NOTE_MS) * (width - 6 - dot) / int(NOTE_MS);
        const int y = stairY(tune.note[i] + away);
        g.fillRect(x, y - dot / 2, dot, dot, fabsf(away) < 0.25f ? LIGHT : fabsf(away) < 1 ? SUN : BAD);
    }
}

void drawStatus(Canvas& g, const char* text, uint8_t ink) {
    g.setTextColor(ink);
    g.drawCentreString(tr(text), 120, 116);
}

// Ecoute toute la suite en une prise (a n'importe quelle octave) ; false si on part
bool listen(Canvas& g, int16_t* block, const Tune& tune, const String& title, std::vector<Sung>& trace) {
    const uint32_t total = tune.count * NOTE_MS, start = millis();
    for (uint32_t elapsed = 0; elapsed < total; elapsed = millis() - start) {
        if (leaving(CardputerWifi::readKeys())) return false;
#if ZAB_CAPTURE
        // Capture : une voix factice qui suit la note a chanter, avec un leger vibrato (jamais
        // parfaitement juste, pour une capture vivante) plutot qu'un micro silencieux
        delay(BLOCK * 1000 / RATE);
        const uint32_t now = millis() - start, at = now;
        const float hz = frequency(tune.note[min(now, total - 1) / NOTE_MS]) * powf(2.0f, sinf(now * 0.01f) * 0.15f / 12);
#else
        if (!M5Cardputer.Mic.record(block, BLOCK, RATE)) continue;
        while (M5Cardputer.Mic.isRecording()) delay(1);
        // L'instant mesure est le milieu du bloc qui vient d'etre enregistre
        constexpr uint32_t HALF = BLOCK * 500 / RATE;
        const uint32_t now = millis() - start, at = now > HALF ? now - HALF : 0;
        float level = 0;
        const float hz = Pitch::detect(block, BLOCK, RATE, 180, level);
#endif
        if (hz >= 70 && at < total) {
            const float away = 12 * log2f(hz / frequency(tune.note[at / NOTE_MS]));
            trace.push_back({at, away - 12 * roundf(away / 12)});
        }
        const int current = min(now, total - 1) / NOTE_MS;
        drawStairs(g, title, tune, trace, current);
        // Le mot ne juge que la note en cours
        if (!trace.empty() && int(trace.back().at / NOTE_MS) == current) {
            const float away = trace.back().away;
            drawStatus(g, fabsf(away) < 0.25f ? N_("In tune !") : away > 0 ? N_("Too high") : N_("Too low"),
                       fabsf(away) < 0.25f ? GOOD : SUN);
        } else {
            drawStatus(g, N_("Now !"), GREY);
        }
        g.fillRect(0, 133, 240 - min(now, total) * 240 / total, 2, THEME);  // le temps qui reste
        g.show();
    }
    return true;
}

// L'ecart retenu pour la note i (valeur du milieu) ; false si elle n'a pas ete entendue
bool gapOf(const std::vector<Sung>& trace, int i, float& away) {
    std::vector<float> found;
    for (const Sung& point : trace) {
        if (point.at >= i * NOTE_MS + SETTLE_MS && point.at < (i + 1) * NOTE_MS) found.push_back(point.away);
    }
    if (found.size() < 3) return false;
    std::sort(found.begin(), found.end());
    away = found[found.size() / 2];
    return true;
}

// Le trace reste affiche, avec une note sur 20 et l'ecart sous chaque repere
// La note sur 20
float markOf(const Tune& tune, const std::vector<Sung>& trace) {
    float total = 0;
    for (int i = 0; i < tune.count; i++) {
        float away;
        // 20 a moins d'un cinquieme de demi-ton, 0 a deux demi-tons
        if (gapOf(trace, i, away)) total += constrain((2.0f - fabsf(away)) / 1.8f * 20, 0.0f, 20.0f);
    }
    return total / tune.count;
}

// La note seule, au milieu, qui ondule jusqu'a Entree ; false si on part
bool showMark(float mark) {
    const String text = String(mark, 1) + " / 20";
    M5Cardputer.Display.fillScreen(BLACK);
    const uint32_t shown = millis();
    for (;;) {
        CardputerWifi::waveLine(text, 58, Player::color());
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (leaving(keys)) return false;
        if (keys.enter && millis() - shown > 600) return true;  // le temps de lacher les touches
        delay(40);
    }
}

void drawResult(Canvas& g, const String& title, const Tune& tune, const std::vector<Sung>& trace) {
    float away[MOST];
    bool heard[MOST];
    for (int i = 0; i < tune.count; i++) {
        heard[i] = gapOf(trace, i, away[i]);
    }
    drawStairs(g, title, tune, trace, -1);
    const int width = columnWidth(tune);
    for (int i = 0; i < tune.count; i++) {
        String said = "-";  // rien entendu
        uint8_t ink = BAD;
        if (heard[i] && fabsf(away[i]) < 0.25f) {
            said = tr("in tune");
            if (g.textWidth(said) > width - 2) said = "OK";
            ink = GOOD;
        } else if (heard[i]) {
            const String cents = String(away[i] > 0 ? "+" : "-") + String(int(fabsf(away[i]) * 100));
            said = cents + " cents";
            if (g.textWidth(said) > width - 2) said = cents;
            ink = fabsf(away[i]) < 1 ? SUN : BAD;
        }
        g.setTextColor(ink);
        g.drawCentreString(said, columnX(tune, i) + width / 2, 118);
    }
    g.show();
}

}  // namespace

void runEcho() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Echo");
    for (int i = 0; i < 4; i++) g.setPaletteColor(REST + i, SHADES[2 * i]);
    static const char* const RULES[] = {"Repeat the sequence : it grows.", "1 : Colors (keys D F G H)",
                                        "2 : Letters (type them)", "Enter : Colors"};
    for (;;) {
        char mode = '1';
        if (!intro("ECHO", RULES, 4, "12", &mode)) return;
        const bool letters = mode == '2';
        do {
            std::vector<char> sequence;
            bool lost = false;
            char expected = 0;
            M5Cardputer.Display.fillScreen(BLACK);
            while (!lost) {
                sequence.push_back(letters ? char('A' + esp_random() % 26) : char(esp_random() % 4));
                const String round = String(tr("Round")) + " " + String(sequence.size());
                if (letters) drawLetter(' ', round + tr(" : listen"));
                else drawPads(g, -1, 0, round + tr(" : listen"));
                if (!wait(700)) return;
                for (char item : sequence) {
                    flash(g, letters, item, max(220, 550 - int(sequence.size()) * 25), round + tr(" : listen"));
                    if (!wait(150)) return;
                }
                if (letters) drawLetter('?', round + tr(" : your turn"));
                else drawPads(g, -1, 0, round + tr(" : your turn"));
                uint32_t unlight = 0;  // sans attente : aucune touche perdue
                int pressed = -1;
                uint32_t pressedAt = 0;
                for (size_t i = 0; i < sequence.size() && !lost;) {
                    if (pressed >= 0) {  // la case s'anime sans bloquer le clavier
                        const uint32_t age = millis() - pressedAt;
                        drawPads(g, age < BURST ? pressed : -1, age, round + tr(" : your turn"));
                        if (age >= BURST) pressed = -1;
                    }
                    if (unlight && int32_t(millis() - unlight) > 0) {
                        unlight = 0;
                        drawLetter('?', round + tr(" : your turn"));
                    }
                    const CardputerWifi::Keys keys = CardputerWifi::readKeys();
                    if (leaving(keys)) return;
                    for (char c : keys.word) {
                        const char* pad = c ? strchr(PAD_KEYS, tolower(c)) : nullptr;
                        const int item = letters ? (isalpha(c) ? toupper(c) : -1) : pad ? pad - PAD_KEYS : -1;
                        if (item < 0 || i >= sequence.size() || lost) continue;
                        if (item != sequence[i]) {
                            lost = true;
                            expected = sequence[i];
                        } else {
                            if (letters) {
                                drawLetter(item, round + tr(" : your turn"));
                                unlight = millis() + 120;
                            } else {
                                pressed = item;
                                pressedAt = millis();
                            }
                            beep(letters ? 300 + (item - 'A') * 30 : TONES[item], 120);
                            i++;
                        }
                    }
                    delay(5);
                }
                while (!lost && pressed >= 0) {  // la derniere case finit son animation
                    const uint32_t age = millis() - pressedAt;
                    drawPads(g, age < BURST ? pressed : -1, age, round + tr(" : your turn"));
                    if (age >= BURST) pressed = -1;
                    delay(10);
                }
                if (!lost && !wait(200)) return;
            }
            beep(160, 500);
            const int score = sequence.size() - 1;
            const String key = letters ? "echoLetters" : "echoColors";
            if (!again("Missed !", String(tr("Score")) + " : " + String(score) + (letters ? "  (" + String(tr("it was")) + " " + String(expected) + ")" : String()),
                       String(tr("Best")) + " : " + String(best(key.c_str(), score)))) {
                return;
            }
        } while (true);
    }
}

void runVocalize() {
    Widgets::openApp();
    Canvas g;
    if (!g.ok) return noMemory("Vocalize");
    g.setPaletteColor(REST, 0x004B28U);  // la bande "juste", vert sombre
    static const char* const RULES[] = {"Listen to the notes,", "then sing them all in a row.",
                                        "Left or Right : the level", "Up or Down : how many notes",
                                        "Any octave. Mark out of 20."};
    if (!intro("VOCALIZE", RULES, 5)) return;
    std::unique_ptr<int16_t[]> block(new (std::nothrow) int16_t[BLOCK]);
    if (!block) return noMemory("Vocalize");
    int level = 0, count = PLAIN_NOTES[0];
    for (;;) {
        if (!chooseSinging(g, level, count)) return;
        Tune tune;
        tune.count = count;
        for (int i = 0; i < count; i++) {
            do tune.note[i] = level == 2 ? esp_random() % 12 : NATURALS[esp_random() % 7];
            while (i && tune.note[i] == tune.note[i - 1]);
            tune.name[i] = (esp_random() % 2 ? SHARPS : FLATS)[tune.note[i]];
        }
        for (int i = 0; i < count; i++) {
            card(String(tr("Listen")) + " " + String(i + 1) + " / " + String(count), tune.name[i], "", Player::color());
            beep(frequency(tune.note[i]), 1000);
            if (!wait(1300)) return;
        }
        String title = String(tr("Sing")) + " : ";
        for (int i = 0; i < count; i++) title += String(i ? " - " : "") + tune.name[i];
        if (g.textWidth(title) > 232) title = tr("Sing");
        std::vector<Sung> trace;
        // Micro et haut-parleur ne marchent pas ensemble
        M5Cardputer.Speaker.end();
        const bool mic = M5Cardputer.Mic.begin();
        bool stay = true;
        if (mic) {
            Player::applyMicGain();
            drawStairs(g, title, tune, trace, 0);
            drawStatus(g, N_("Get ready..."), GREY);
            g.show();
            stay = wait(1000) && listen(g, block.get(), tune, title, trace);
            M5Cardputer.Mic.end();
        }
        M5Cardputer.Speaker.begin();
        Player::applySettings();
        if (!stay) return;
        if (!showMark(markOf(tune, trace))) return;
        drawResult(g, title, tune, trace);  // puis le detail, note par note
        if (!wait(600)) return;  // le temps de lacher les touches
        for (;;) {
            const CardputerWifi::Keys keys = CardputerWifi::readKeys();
            if (leaving(keys)) return;
            if (keys.enter) break;
            delay(10);
        }
    }
}
