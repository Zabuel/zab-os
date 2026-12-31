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
constexpr uint32_t SINGING = 3000;  // ms pour chanter une note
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

// La hauteur a atteindre (au milieu) et celle qu'on chante, a un ton et demi pres
void drawPitch(Canvas& g, const String& title, const String& name, const std::vector<std::pair<uint16_t, float>>& trace,
               uint32_t elapsed) {
    constexpr int LEFT = 30, RIGHT = 236, MID = 68, STEP = 15;  // STEP : points d'ecran par demi-ton
    g.fillScreen(BACK);
    g.setTextColor(LIGHT);
    g.drawString(title, 4, 0);
    g.fillRect(LEFT, MID - STEP / 4, RIGHT - LEFT, STEP / 2 + 1, GOOD);  // juste
    g.fillRect(LEFT, MID, RIGHT - LEFT, 1, LIGHT);
    for (int half = -3; half <= 3; half++) {
        if (!half) continue;
        for (int x = LEFT; x < RIGHT; x += 6) g.drawPixel(x, MID - half * STEP, GREY);
    }
    g.setTextColor(GOOD);
    g.drawString(name, 3, MID - 8);
    g.setTextColor(GREY);
    g.drawString("+", 12, MID - 2 * STEP - 8);
    g.drawString("-", 13, MID + 2 * STEP - 8);
    for (const auto& point : trace) {
        const float away = constrain(point.second, -3.0f, 3.0f);
        const int x = LEFT + point.first * (RIGHT - LEFT - 5) / SINGING, y = MID - away * STEP;
        g.fillRect(x, y - 2, 5, 5, fabsf(away) < 0.25f ? LIGHT : fabsf(away) < 1 ? SUN : BAD);  // juste : blanc sur la bande verte
    }
    if (!trace.empty()) {
        const float away = trace.back().second;
        g.setTextColor(fabsf(away) < 0.25f ? GOOD : SUN);
        g.drawCentreString(tr(fabsf(away) < 0.25f ? N_("In tune !") : away > 0 ? N_("Too high") : N_("Too low")), 120, 115);
    } else {
        g.setTextColor(GREY);
        g.drawCentreString(tr("Now !"), 120, 115);
    }
    g.fillRect(0, 133, 240 - min(elapsed, SINGING) * 240 / SINGING, 2, THEME);  // le temps qui reste
    g.show();
}

// Ecart en demi-tons entre ce qu'on chante (a n'importe quelle octave) et la note
float listen(Canvas& g, int16_t* block, int note, const String& title, const String& name, bool& heard) {
    std::vector<std::pair<uint16_t, float>> trace;  // l'instant et l'ecart de chaque mesure
    const uint32_t start = millis();
    drawPitch(g, title, name, trace, 0);
    for (uint32_t elapsed = 0; elapsed < SINGING; elapsed = millis() - start) {
        if (!M5Cardputer.Mic.record(block, BLOCK, RATE)) continue;
        while (M5Cardputer.Mic.isRecording()) delay(1);
        float level = 0;
        const float hz = Pitch::detect(block, BLOCK, RATE, 180, level);
        if (hz >= 70) {
            const float away = 12 * log2f(hz / frequency(note));
            trace.push_back({uint16_t(millis() - start), away - 12 * roundf(away / 12)});
        }
        drawPitch(g, title, name, trace, millis() - start);
    }
    heard = trace.size() >= 4;
    if (!heard) return 6;
    std::vector<float> found;
    for (const auto& point : trace) found.push_back(point.second);
    std::sort(found.begin(), found.end());
    return found[found.size() / 2];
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
    static const char* const RULES[] = {"Listen to the notes,", "then sing them one by one.",
                                        "Left or Right : the level", "Up or Down : how many notes",
                                        "Any octave. Mark out of 20."};
    if (!intro("VOCALIZE", RULES, 5)) return;
    std::unique_ptr<int16_t[]> block(new (std::nothrow) int16_t[BLOCK]);
    if (!block) return noMemory("Vocalize");
    int level = 0, count = PLAIN_NOTES[0];
    for (;;) {
        if (!chooseSinging(g, level, count)) return;
        int note[MOST];
        String name[MOST];
        for (int i = 0; i < count; i++) {
            do note[i] = level == 2 ? esp_random() % 12 : NATURALS[esp_random() % 7];
            while (i && note[i] == note[i - 1]);
            name[i] = (esp_random() % 2 ? SHARPS : FLATS)[note[i]];
        }
        for (int i = 0; i < count; i++) {
            card(String(tr("Listen")) + " " + String(i + 1) + " / " + String(count), name[i], "", Player::color());
            beep(frequency(note[i]), 1000);
            if (!wait(1300)) return;
        }
        float total = 0;
        String detail;
        for (int i = 0; i < count; i++) {
            const String title = String(tr("Sing")) + " " + String(i + 1) + " / " + String(count) + " : " + name[i];
            card(String(tr("Sing")) + " " + String(i + 1) + " / " + String(count), name[i], N_("Now !"), GREEN);
            if (!wait(600)) return;
            // Micro et haut-parleur ne marchent pas ensemble
            M5Cardputer.Speaker.end();
            const bool mic = M5Cardputer.Mic.begin();
            bool heard = false;
            float away = 6;
            if (mic) {
                Player::applyMicGain();
                away = listen(g, block.get(), note[i], title, name[i], heard);
                M5Cardputer.Mic.end();
            }
            M5Cardputer.Speaker.begin();
            Player::applySettings();
            // 20 a moins d'un cinquieme de demi-ton, 0 a deux demi-tons
            const float mark = heard ? constrain((2.0f - fabsf(away)) / 1.8f * 20, 0.0f, 20.0f) : 0;
            total += mark;
            detail += String(int(roundf(mark))) + (i < count - 1 ? "  " : "");
            const String said = !heard ? String(tr("No voice heard"))
                                       : fabsf(away) < 0.25f ? String(tr("In tune !"))
                                                             : String(tr(away > 0 ? N_("Too high") : N_("Too low"))) + " : " +
                                                                   String(int(fabsf(away) * 100)) + " cents";
            card(String(tr("Note")) + " " + name[i], String(int(roundf(mark))), said, mark >= 14 ? GREEN : mark >= 8 ? YELLOW : RED);
            if (!wait(1500)) return;
        }
        if (!again(String(tr("Mark")) + " : " + String(total / count, 1) + " / 20", detail)) return;
    }
}
