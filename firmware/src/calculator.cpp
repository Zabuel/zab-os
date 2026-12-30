// Calculatrice : on tape le calcul, Entree le resout.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <vector>

#include "apps.h"
#include "calc.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr size_t MAX_TYPED = 60, KEPT = 20;
constexpr int VISIBLE = 5, ROW = 18;  // lignes de l'historique

struct Past {
    String input, result;
};

String formatted(double value) {
    char text[32];
    snprintf(text, sizeof(text), "%.10g", value == 0 ? 0.0 : value);
    return text;
}

// Comme on l'ecrirait : espaces autour des signes, "x", "sqrt" et "Ans"
String readable(const String& input) {
    String out;
    char before = 0;
    for (char c : input) {
        // "-" est un signe d'operation seulement apres une valeur
        const bool binary = strchr("+-*/", c) && before && (isdigit((unsigned char)before) || strchr(".)%A", before));
        if (binary) out += String(' ') + (c == '*' ? 'x' : c) + ' ';
        else if (c == 'r') out += "sqrt ";
        else if (c == 'A') out += "Ans";
        else out += c;
        before = c;
    }
    return out;
}

// La fin d'un texte trop long reste visible
String tail(lgfx::LovyanGFX& g, String text, int width) {
    while (g.textWidth(text) > width) text.remove(0, 1);
    return text;
}

// Deux couleurs seulement, celle de zab-os et le noir ; la saisie est en blanc
void drawTitle(lgfx::LovyanGFX& g, const char* title, uint16_t tint) {
    g.fillScreen(BLACK);
    g.setTextColor(tint);
    g.drawString(tr(title), 8, 2);
    drawWifiIcon(tint);
    g.drawFastHLine(0, 20, 240, tint);
}

void drawScreen(const String& input, const String& result) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& g = CardputerWifi::gfx();
        const uint16_t tint = color();
        drawTitle(g, N_("CALCULATOR"), tint);

        // La plus grande police qui tient
        static const lgfx::IFont* const FONTS[] = {&Fonts::bold24, &Fonts::bold18,
                                                   &Fonts::bold12, &Fonts::bold9};
        for (const lgfx::IFont* font : FONTS) {
            g.setFont(font);
            if (g.textWidth(result) <= 228) break;
        }
        g.setTextDatum(middle_center);
        g.drawString(result, 120, 60);
        g.setTextDatum(top_left);
        g.setFont(&Fonts::small);

        g.drawRoundRect(4, 101, 232, 18, 3, tint);
        g.setTextColor(WHITE);
        g.drawString(tail(g, readable(input) + "_", 220), 10, 102);
        g.setTextColor(tint);
        g.drawString(tr("H : History"), 8, 119);
        g.drawRightString(tr("Fn + H : Help"), 232, 119);
    });
}

void drawHistory(const std::vector<Past>& past, int selected, int first) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& g = CardputerWifi::gfx();
        const uint16_t tint = color();
        drawTitle(g, N_("HISTORY"), tint);
        if (past.empty()) g.drawCentreString(tr("Nothing yet"), 120, 60);
        for (int row = 0; row < VISIBLE && first + row < int(past.size()); row++) {
            const int i = first + row;
            const int y = 24 + row * ROW;
            if (i == selected) g.fillRect(4, y, 232, 17, tint);
            g.setTextColor(i == selected ? BLACK : tint);
            g.drawString(tail(g, readable(past[i].input) + " = " + past[i].result, 224), 8, y + 1);
        }
        g.setTextColor(tint);
        g.drawString(tr("Enter : Use"), 8, 119);
        g.drawRightString(tr("Del : Back"), 232, 119);
    });
}

// Haut, bas pour choisir ; renvoie le rang choisi, -1 sinon
int browseHistory(const std::vector<Past>& past) {
    const int count = past.size();
    int selected = max(0, count - 1), first = max(0, count - VISIBLE);
    drawHistory(past, selected, first);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.esc) return -1;
        if (keys.enter && count) return selected;
        for (char c : keys.word) {
            if (c == 'h' || c == 'H') return -1;
            if ((c != ';' && c != '.') || !count) continue;
            selected = (selected + (c == ';' ? count - 1 : 1)) % count;
            first = max(0, max(min(first, selected), selected - VISIBLE + 1));
            drawHistory(past, selected, first);
        }
        delay(10);
    }
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "0-9 : Type",
        "Enter : Compute",
        "= or + : Add",
        "- : Subtract",
        "x or * : Multiply",
        "/ : Divide",
        "[ or ( : Open bracket",
        "] or ) : Close bracket",
        ", or . : Decimal point",
        "^ : Power",
        "r : Square root",
        "% : Divide by 100",
        "a : Last result",
        "c : Clear",
        "h : History",
        "Del : Erase",
        "Esc : Menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi() {
    std::vector<Past> past;
    String input, result;
    double answer = 0;
    bool help = false, done = false;  // done : le calcul affiche est resolu

    drawScreen(input, result);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) return;
        if (help) {
            for (char c : keys.word) scrollHelp(c);
            bool close = keys.del;
            for (char c : keys.word) close = close || c == 'h' || c == 'H';
            if (close) {
                help = false;
                drawScreen(input, result);
            }
            delay(10);
            continue;
        }
        bool redraw = false;
        if (keys.del && input.length()) {
            input.remove(input.length() - 1);
            result = "";
            done = false;
            redraw = true;
        }
        for (char c : keys.word) {
            if (c == 'h' || c == 'H') {
                if (fn) {
                    help = true;
                    drawHelpScreen();
                } else {
                    const int chosen = browseHistory(past);
                    if (chosen >= 0) {  // le calcul revient, pret a etre modifie
                        input = past[chosen].input;
                        result = past[chosen].result;
                        done = false;
                    }
                    redraw = true;
                }
                break;
            }
            if (fn) continue;
            // Les touches sans Shift donnent les signes les plus utiles
            if (c == '=') c = '+';
            if (c == 'x' || c == 'X') c = '*';
            if (c == '[') c = '(';
            if (c == ']') c = ')';
            if (c == ',') c = '.';
            if (c == 'a') c = 'A';
            if (c == 'c') {
                input = result = "";
                done = false;
                redraw = true;
                continue;
            }
            if (!c || !strchr("0123456789.+-*/^%()rA", c)) continue;
            if (done) {  // apres un resultat : un signe le reprend, un chiffre repart
                input = strchr("+-*/^%", c) ? "A" : "";
                result = "";
                done = false;
            }
            if (input.length() < MAX_TYPED) input += c;
            result = "";
            redraw = true;
        }
        if (!help && keys.enter && input.length()) {
            double value;
            if (Calc::Parser(input.c_str(), answer).run(value)) {
                answer = value;
                result = formatted(value);
                past.push_back({input, result});
                if (past.size() > KEPT) past.erase(past.begin());
                done = true;
            } else {
                result = tr("Error");
            }
            redraw = true;
        }
        if (redraw && !help) drawScreen(input, result);
        delay(10);
    }
}

}  // namespace

void runCalculator() {
    openApp();
    loopUi();
}
