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
#include "player.h"
#include "widgets.h"

using namespace Game;

namespace {

// --------------------------------------------------------------------- Echo

constexpr uint16_t PADS[] = {RED, GREEN, 0x365D, YELLOW};
constexpr int TONES[] = {392, 494, 587, 784};

// Les quatre cases ; "lit" : celle qui brille (-1 : aucune)
void drawPads(int lit, const String& note) {
    auto& lcd = M5Cardputer.Display;
    for (int i = 0; i < 4; i++) {
        const int x = 4 + i * 59;
        lcd.fillRoundRect(x, 40, 55, 60, 8, i == lit ? PADS[i] : BLACK);
        lcd.drawRoundRect(x, 40, 55, 60, 8, PADS[i]);
        lcd.setTextColor(i == lit ? BLACK : PADS[i]);
        lcd.drawCentreString(String(i + 1), x + 27, 62);
    }
    lcd.fillRect(0, 110, 240, 25, BLACK);
    lcd.setTextColor(DARKGREY);
    lcd.drawCentreString(note, 120, 116);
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
void flash(bool letters, char item, int ms, const String& note) {
    if (letters) {
        drawLetter(item, note);
        beep(300 + (item - 'A') * 30, ms);
    } else {
        drawPads(item, note);
        beep(TONES[int(item)], ms);
    }
    delay(ms);
    if (letters) drawLetter(' ', note);
    else drawPads(-1, note);
}

// ----------------------------------------------------------------- Vocalize

constexpr int NOTES = 5, RATE = 16000, BLOCK = 1024;
const char* const SHARPS[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const char* const FLATS[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};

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

// Ecart en demi-tons entre ce qu'on chante (a n'importe quelle octave) et la note
float listen(int16_t* block, int note, bool& heard) {
    std::vector<float> found;
    const uint32_t start = millis();
    while (millis() - start < 2500 && found.size() < 24) {
        if (!M5Cardputer.Mic.record(block, BLOCK, RATE)) continue;
        while (M5Cardputer.Mic.isRecording()) delay(1);
        float level = 0;
        const float hz = Pitch::detect(block, BLOCK, RATE, 180, level);
        if (hz < 70) continue;
        const float away = 12 * log2f(hz / frequency(note));
        found.push_back(away - 12 * roundf(away / 12));
    }
    heard = found.size() >= 4;
    if (!heard) return 6;
    std::sort(found.begin(), found.end());
    return found[found.size() / 2];
}

}  // namespace

void runEcho() {
    Widgets::openApp();
    static const char* const RULES[] = {"Repeat the sequence : it grows.", "1 : Colors (keys 1 to 4)",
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
                else drawPads(-1, round + tr(" : listen"));
                if (!wait(700)) return;
                for (char item : sequence) {
                    flash(letters, item, max(220, 550 - int(sequence.size()) * 25), round + tr(" : listen"));
                    if (!wait(150)) return;
                }
                if (letters) drawLetter('?', round + tr(" : your turn"));
                else drawPads(-1, round + tr(" : your turn"));
                uint32_t unlight = 0;  // sans attente : aucune touche perdue
                for (size_t i = 0; i < sequence.size() && !lost;) {
                    if (unlight && int32_t(millis() - unlight) > 0) {
                        unlight = 0;
                        if (letters) drawLetter('?', round + tr(" : your turn"));
                        else drawPads(-1, round + tr(" : your turn"));
                    }
                    const CardputerWifi::Keys keys = CardputerWifi::readKeys();
                    if (leaving(keys)) return;
                    for (char c : keys.word) {
                        const int item = letters ? (isalpha(c) ? toupper(c) : -1) : (c >= '1' && c <= '4' ? c - '1' : -1);
                        if (item < 0 || i >= sequence.size() || lost) continue;
                        if (item != sequence[i]) {
                            lost = true;
                            expected = sequence[i];
                        } else {
                            if (letters) drawLetter(item, round + tr(" : your turn"));
                            else drawPads(item, round + tr(" : your turn"));
                            beep(letters ? 300 + (item - 'A') * 30 : TONES[item], 120);
                            unlight = millis() + 120;
                            i++;
                        }
                    }
                    delay(5);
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
    static const char* const RULES[] = {"Listen to 5 notes,", "then sing them one by one.",
                                        "Any octave counts.", "Your mark is out of 20."};
    if (!intro("VOCALIZE", RULES, 4)) return;
    std::unique_ptr<int16_t[]> block(new (std::nothrow) int16_t[BLOCK]);
    if (!block) return noMemory("Vocalize");
    for (;;) {
        int note[NOTES];
        String name[NOTES];
        for (int i = 0; i < NOTES; i++) {
            do note[i] = esp_random() % 12;
            while (i && note[i] == note[i - 1]);
            name[i] = (esp_random() % 2 ? SHARPS : FLATS)[note[i]];
        }
        for (int i = 0; i < NOTES; i++) {
            card(String(tr("Listen")) + " " + String(i + 1) + " / " + String(NOTES), name[i], "", Player::color());
            beep(frequency(note[i]), 1000);
            if (!wait(1300)) return;
        }
        float total = 0;
        String detail;
        for (int i = 0; i < NOTES; i++) {
            card(String(tr("Sing")) + " " + String(i + 1) + " / " + String(NOTES), name[i], N_("Now !"), GREEN);
            if (!wait(350)) return;
            // Micro et haut-parleur ne marchent pas ensemble
            M5Cardputer.Speaker.end();
            const bool mic = M5Cardputer.Mic.begin();
            bool heard = false;
            float away = 6;
            if (mic) {
                Player::applyMicGain();
                away = listen(block.get(), note[i], heard);
                M5Cardputer.Mic.end();
            }
            M5Cardputer.Speaker.begin();
            Player::applySettings();
            // 20 a moins d'un cinquieme de demi-ton, 0 a deux demi-tons
            const float mark = heard ? constrain((2.0f - fabsf(away)) / 1.8f * 20, 0.0f, 20.0f) : 0;
            total += mark;
            detail += String(int(roundf(mark))) + (i < NOTES - 1 ? "  " : "");
            const String said = !heard ? String(tr("No voice heard"))
                                       : fabsf(away) < 0.25f ? String(tr("In tune !"))
                                                             : String(tr(away > 0 ? N_("Too high") : N_("Too low"))) + " : " +
                                                                   String(int(fabsf(away) * 100)) + " cents";
            card(String(tr("Note")) + " " + name[i], String(int(roundf(mark))), said, mark >= 14 ? GREEN : mark >= 8 ? YELLOW : RED);
            if (!wait(1500)) return;
        }
        if (!again(String(tr("Mark")) + " : " + String(total / NOTES, 1) + " / 20", detail)) return;
    }
}
