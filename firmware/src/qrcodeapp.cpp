// QR Code : un texte ou un lien tape au clavier, ou l'acces a un Wi-Fi
// enregistre, a scanner avec un telephone.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <vector>

#include "apps.h"
#include "i18n.h"
#include "player.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr char SAVED[] = ZAB_CONFIG "/zab-qr.json";
constexpr size_t MAX_TEXT = 150, KEPT = 20;  // au-dela, le code devient trop fin
constexpr int VISIBLE = 5, ROW = 18;

enum class Next { Back, Menu };

std::vector<String> loadTexts() {
    std::vector<String> texts;
    File file = SD.open(SAVED);
    if (!file) return texts;
    JsonDocument document;
    if (!deserializeJson(document, file)) {
        for (JsonVariant v : document["texts"].as<JsonArray>()) texts.push_back(v.as<String>());
    }
    file.close();
    return texts;
}

void saveTexts(const std::vector<String>& texts) {
    JsonDocument document;
    JsonArray array = document["texts"].to<JsonArray>();
    for (const String& text : texts) array.add(text);
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(SAVED, FILE_WRITE);
    if (!file) return;
    serializeJson(document, file);
    file.close();
}

// Le plus recent en tete, sans doublon
void remember(std::vector<String>& texts, const String& text) {
    for (size_t i = 0; i < texts.size(); i++) {
        if (texts[i] == text) {
            texts.erase(texts.begin() + i);
            break;
        }
    }
    texts.insert(texts.begin(), text);
    if (texts.size() > KEPT) texts.resize(KEPT);
    saveTexts(texts);
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Up / Down : Select",
        "Enter : Open / Show",
        "D : Delete a saved text",
        "Typing : Enter shows the code",
        "Typing : Fn + H help",
        "Scan it with a phone camera",
        "Wi-Fi codes ask for the PIN",
        tr("Del : Back"),
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

// Aide jusqu'a H, Del ou Esc
Next help() {
    drawHelpScreen();
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return Next::Back;
        for (char c : keys.word) {
            if (isEscape(c)) return Next::Menu;
            if (c == 'h' || c == 'H') return Next::Back;
            scrollHelp(c);
        }
        delay(10);
    }
}

// Le code a gauche, sur fond blanc pour etre lu ; a droite de quoi le reconnaitre
Next showCode(const String& content, const String& label) {
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            auto& lcd = M5Cardputer.Display;
            lcd.fillScreen(BLACK);
            lcd.qrcode(content.c_str(), 0, 0, 135, 1, true);
            lcd.setTextColor(color());
            lcd.drawString("QR CODE", 144, 4);
            lcd.setTextColor(WHITE);
            for (int i = 0; i < 4 && i * 11 < int(label.length()); i++) {
                lcd.drawString(label.substring(i * 11, i * 11 + 11), 144, 30 + i * 17);
            }
            lcd.setTextColor(DARKGREY);
            lcd.drawString(tr("Del : Back"), 144, 101);
            lcd.drawString(tr("H : Help"), 144, 119);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.enter) return Next::Back;
        for (char c : keys.word) {
            if (isEscape(c)) return Next::Menu;
            if (c == 'h' || c == 'H') {
                if (help() == Next::Menu) return Next::Menu;
                redraw = true;
            }
        }
        delay(10);
    }
}

// Saisie sur quelques lignes. Renvoie Menu avec Esc ; "text" vide : abandon
Next typeText(String& text) {
    constexpr int PER_LINE = 27, LINES_SHOWN = 4;
    text = "";
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                lcd.fillScreen(BLACK);
                drawHeader("QR CODE", String(text.length()) + " / " + String(MAX_TEXT));
                lcd.drawRoundRect(4, 26, 232, 76, 4, color());
                lcd.setTextColor(WHITE);
                const String shown = text + "_";
                const int lines = (shown.length() + PER_LINE - 1) / PER_LINE;
                const int first = max(0, lines - LINES_SHOWN);
                for (int i = first; i < lines; i++) {
                    lcd.drawString(shown.substring(i * PER_LINE, (i + 1) * PER_LINE), 12, 32 + (i - first) * 17);
                }
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Enter : Show"), 8, 119);
                lcd.drawRightString(tr("Fn + H : Help"), 232, 119);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) return Next::Menu;
        if (keys.del) {
            if (!text.length()) return Next::Back;
            dropLast(text);
            redraw = true;
        }
        for (char c : keys.word) {
            if (fn && (c == 'h' || c == 'H')) {
                if (help() == Next::Menu) return Next::Menu;
            } else if (text.length() < MAX_TEXT) {
                text += c;
            }
            redraw = true;
        }
        if (keys.enter && text.length()) return Next::Back;
        delay(10);
    }
}

// Caracteres reserves du format Wi-Fi des codes QR
String escaped(const String& value) {
    String out;
    for (char c : value) {
        if (strchr("\\;,:\"", c)) out += '\\';
        out += c;
    }
    return out;
}

// Le mot de passe devient lisible par qui scanne : le code PIN est redemande
Next shareWifi() {
    if (!CardputerWifi::hasPin()) {
        CardputerWifi::showAndWait("No saved network", "Run Wi-Fi Setup first");
        return Next::Back;
    }
    CardputerWifi::clearEscape();
    if (!CardputerWifi::confirmPin()) return CardputerWifi::escaped() ? Next::Menu : Next::Back;
    const std::vector<CardputerWifi::Network> networks = CardputerWifi::load();
    if (networks.empty()) {
        CardputerWifi::showAndWait("No saved network", "Run Wi-Fi Setup first");
        return Next::Back;
    }
    std::vector<String> names;
    for (const CardputerWifi::Network& net : networks) names.push_back(net.ssid);
    int choice = 0;
    while (true) {
        CardputerWifi::clearEscape();
        choice = CardputerWifi::selectFromList("Wi-Fi to share", names, choice);
        if (choice < 0) return CardputerWifi::escaped() ? Next::Menu : Next::Back;
        const CardputerWifi::Network& net = networks[choice];
        const String content = "WIFI:T:" + String(net.password.length() ? "WPA" : "nopass") + ";S:" +
                               escaped(net.ssid) + ";P:" + escaped(net.password) + ";;";
        if (showCode(content, "Wi-Fi : " + net.ssid) == Next::Menu) return Next::Menu;
    }
}

void drawList(const std::vector<String>& texts, int selected, int first) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        drawHeader("QR CODE", "");
        const int count = texts.size() + 2;
        for (int row = 0; row < VISIBLE && first + row < count; row++) {
            const int i = first + row;
            const int y = 24 + row * ROW;
            String label = i == 0 ? String(tr("+ New text")) : i == 1 ? String(tr("+ Share a Wi-Fi")) : texts[i - 2];
            while (lcd.textWidth(label) > 220) dropLast(label);
            if (i == selected) lcd.fillRect(4, y, 232, 17, color());
            lcd.setTextColor(i == selected ? BLACK : i < 2 ? color() : WHITE);
            lcd.drawString(label, 10, y + 1);
        }
        drawFooter(selected < 2 ? "Enter : Open" : "Enter : Show  D : Delete");
    });
}

}  // namespace

void runQrCode() {
    openApp();
    std::vector<String> texts = loadTexts();
    int selected = 0, first = 0;
    bool redraw = true;
    while (true) {
        const int count = texts.size() + 2;
        if (redraw) {
            redraw = false;
            selected = min(selected, count - 1);
            first = max(0, max(min(first, selected), selected - VISIBLE + 1));
            drawList(texts, selected, first);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return;
        Next next = Next::Back;
        if (keys.enter) {
            redraw = true;
            if (selected == 0) {
                String text;
                next = typeText(text);
                if (next == Next::Back && text.length()) {
                    remember(texts, text);
                    selected = 2;
                    next = showCode(text, text);
                }
            } else if (selected == 1) {
                next = shareWifi();
            } else {
                const String text = texts[selected - 2];
                next = showCode(text, text);
            }
        }
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == ';' || c == '.') {
                selected = (selected + (c == ';' ? count - 1 : 1)) % count;
                redraw = true;
            } else if (c == 'h' || c == 'H') {
                next = help();
                redraw = true;
            } else if ((c == 'd' || c == 'D') && selected >= 2) {
                texts.erase(texts.begin() + selected - 2);
                saveTexts(texts);
                redraw = true;
                break;
            }
        }
        if (next == Next::Menu) return;
        delay(10);
    }
}
