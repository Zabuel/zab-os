// Days Left : le nombre de jours avant des evenements.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <time.h>
#include <algorithm>
#include <vector>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr char SAVED[] = ZAB_CONFIG "/zab-days.json";
constexpr size_t MAX_NAME = 24, KEPT = 30;
constexpr int VISIBLE = 5, ROW = 18;
constexpr uint16_t DIM_INK = 0x4208;

enum class Next { Back, Menu, Done };

struct Event {
    String name;
    int year, month, day;
};

int monthDays(int year, int month) {
    static const int DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100) || year % 400 == 0;
    return DAYS[month - 1] + (month == 2 && leap ? 1 : 0);
}

// Numero du jour depuis une origine fixe : deux dates se soustraient
long dayNumber(int year, int month, int day) {
    if (month < 3) {
        year--;
        month += 12;
    }
    return 365L * year + year / 4 - year / 100 + year / 400 + (153 * (month - 3) + 2) / 5 + day;
}

tm today() {
    const time_t now = time(nullptr);
    tm date;
    localtime_r(&now, &date);
    return date;
}

long daysLeft(const Event& e) {
    const tm now = today();
    return dayNumber(e.year, e.month, e.day) - dayNumber(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday);
}

String dateText(const Event& e) {
    char text[16];
    snprintf(text, sizeof(text), "%02d/%02d/%04d", e.day, e.month, e.year);
    return text;
}

// L'heure reste apres un redemarrage ; sinon elle est prise sur Internet
bool readClock() {
    const String zone = Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3");
    setenv("TZ", zone.c_str(), 1);
    tzset();
    if (time(nullptr) > 1700000000) return true;
    if (!ensureWifi()) return false;
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setTextColor(DARKGREY);
    M5Cardputer.Display.drawCentreString("Getting the date...", 120, 60);
    configTzTime(zone.c_str(), "pool.ntp.org", "time.google.com");
    const uint32_t start = millis();
    while (time(nullptr) <= 1700000000 && millis() - start < 10000) delay(100);
    if (time(nullptr) > 1700000000) return true;
    CardputerWifi::showAndWait("Days Left", "No time server");
    return false;
}

void sortEvents(std::vector<Event>& events) {
    std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return dayNumber(a.year, a.month, a.day) < dayNumber(b.year, b.month, b.day);
    });
}

std::vector<Event> loadEvents() {
    std::vector<Event> events;
    File file = SD.open(SAVED);
    if (!file) return events;
    JsonDocument document;
    if (!deserializeJson(document, file)) {
        for (JsonObject o : document["events"].as<JsonArray>()) {
            const Event e{o["name"].as<String>(), o["year"] | 0, o["month"] | 0, o["day"] | 0};
            if (e.month >= 1 && e.month <= 12 && e.day >= 1 && e.day <= 31) events.push_back(e);
        }
    }
    file.close();
    sortEvents(events);
    return events;
}

void saveEvents(const std::vector<Event>& events) {
    JsonDocument document;
    JsonArray array = document["events"].to<JsonArray>();
    for (const Event& e : events) {
        JsonObject o = array.add<JsonObject>();
        o["name"] = e.name;
        o["year"] = e.year;
        o["month"] = e.month;
        o["day"] = e.day;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(SAVED, FILE_WRITE);
    if (!file) return;
    serializeJson(document, file);
    file.close();
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Left / Right : Other event",
        "L : List of events",
        "List : N new event",
        "List : D delete the event",
        "List : Up / Down select",
        "List : Enter shows it",
        "Date : Left / Right field",
        "Date : Up / Down or digits",
        "Name : Fn + H help",
        "C : Change the color",
        "Del : Back",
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

void drawEvent(const std::vector<Event>& events, int index) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        drawHeader("DAYS LEFT", events.empty() ? String() : String(index + 1) + " / " + String(events.size()));
        if (events.empty()) {
            lcd.setTextColor(WHITE);
            lcd.drawCentreString("No event yet", 120 + ox, 52 + oy);
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString("L : List, then N : New", 120 + ox, 74 + oy);
            drawFooter("L : List");
            return;
        }
        const Event& e = events[index];
        lcd.setTextColor(WHITE);
        lcd.setFont(&fonts::FreeSansBold9pt7b);
        String name = e.name;
        while (lcd.textWidth(name) > 232) name.remove(name.length() - 1);
        lcd.drawCentreString(name, 120 + ox, 23 + oy);

        const long left = daysLeft(e);
        const uint16_t ink = left < 0 ? DIM_INK : color();
        // Libelle jusqu'a 42 et bas d'ecran a partir de 118 : 10 px de chaque cote
        lcd.fillRoundRect(65 + ox, 52 + oy, 110, 56, 10, ink);
        lcd.setTextColor(left < 0 ? WHITE : BLACK);
        const String number = String(labs(left));
        // Centre sur la hauteur des chiffres (34, 26 ou 18 px selon la police), et
        // non sur celle de la police, qui reserve la place des jambages
        int baseline = 95;
        lcd.setFont(&fonts::FreeSansBold24pt7b);
        if (lcd.textWidth(number) > 100) {
            lcd.setFont(&fonts::FreeSansBold18pt7b);
            baseline = 92;
        }
        if (lcd.textWidth(number) > 100) {
            lcd.setFont(&fonts::FreeSansBold12pt7b);
            baseline = 88;
        }
        lcd.setTextDatum(baseline_center);
        lcd.drawString(number, 120 + ox, baseline + oy);
        lcd.setTextDatum(top_left);
        lcd.setFont(&fonts::Font2);
        if (events.size() > 1) {
            lcd.fillTriangle(40 + ox, 80 + oy, 50 + ox, 71 + oy, 50 + ox, 89 + oy, color());
            lcd.fillTriangle(200 + ox, 80 + oy, 190 + ox, 71 + oy, 190 + ox, 89 + oy, color());
        }
        drawFooter(dateText(e));
    });
}

// Saisie du nom. Back : abandon ; Done : valide
Next typeName(String& name) {
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader("NEW EVENT", String(name.length()) + " / " + String(MAX_NAME));
                lcd.setTextColor(DARKGREY);
                lcd.drawString("Name of the event", 8 + ox, 34 + oy);
                lcd.drawRoundRect(4 + ox, 56 + oy, 232, 28, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(name + "_", 12 + ox, 62 + oy);
                lcd.setTextColor(DARKGREY);
                lcd.drawString("Enter : Date", 8 + ox, 119 + oy);
                lcd.drawRightString("Fn + H : Help", 232 + ox, 119 + oy);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) return Next::Menu;
        if (keys.del) {
            if (!name.length()) return Next::Back;
            name.remove(name.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (fn && (c == 'h' || c == 'H')) {
                if (help() == Next::Menu) return Next::Menu;
            } else if (name.length() < MAX_NAME) {
                name += c;
            }
            redraw = true;
        }
        String trimmed = name;
        trimmed.trim();
        if (keys.enter && trimmed.length()) return Next::Done;
        delay(10);
    }
}

// Saisie de la date, champ par champ. Back : retour au nom ; Done : valide
Next typeDate(Event& e) {
    constexpr int X[] = {40, 92, 146}, W[] = {42, 42, 66};
    int field = 0, typed = 0;
    bool redraw = true;
    auto limit = [&]() {
        e.year = constrain(e.year, 2000, 2099);
        e.month = constrain(e.month, 1, 12);
        e.day = constrain(e.day, 1, monthDays(e.year, e.month));
    };
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader("NEW EVENT", "");
                lcd.setTextColor(DARKGREY);
                lcd.drawCentreString("Date of the event", 120 + ox, 30 + oy);
                const int value[] = {e.day, e.month, e.year};
                lcd.setFont(&fonts::FreeSansBold12pt7b);
                for (int i = 0; i < 3; i++) {
                    char text[8];
                    snprintf(text, sizeof(text), i == 2 ? "%04d" : "%02d", value[i]);
                    if (i == field) lcd.fillRoundRect(X[i] + ox, 58 + oy, W[i], 30, 6, color());
                    else lcd.drawRoundRect(X[i] + ox, 58 + oy, W[i], 30, 6, DIM_INK);
                    lcd.setTextColor(i == field ? BLACK : WHITE);
                    lcd.drawCentreString(text, X[i] + W[i] / 2 + ox, 63 + oy);
                }
                lcd.setFont(&fonts::Font2);
                drawFooter("Enter : Save");
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return Next::Back;
        if (keys.enter) {
            limit();
            return Next::Done;
        }
        for (char c : keys.word) {
            int* value = field == 0 ? &e.day : field == 1 ? &e.month : &e.year;
            if (isEscape(c)) return Next::Menu;
            if (c == ',' || c == '/') {
                limit();
                field = (field + (c == '/' ? 1 : 2)) % 3;
                typed = 0;
            } else if (c == ';' || c == '.') {
                const int step = c == ';' ? 1 : -1;
                const int low = field == 2 ? 2000 : 1;
                const int high = field == 0 ? monthDays(e.year, e.month) : field == 1 ? 12 : 2099;
                *value += step;
                if (*value > high) *value = low;
                if (*value < low) *value = high;
                typed = 0;
                if (field) limit();
            } else if (c >= '0' && c <= '9') {
                *value = typed ? *value * 10 + (c - '0') : c - '0';
                if (++typed == (field == 2 ? 4 : 2)) {
                    limit();
                    typed = 0;
                    if (field < 2) field++;
                }
            } else if (c == 'h' || c == 'H') {
                if (help() == Next::Menu) return Next::Menu;
            }
            redraw = true;
        }
        delay(10);
    }
}

// Nouvel evenement ; "added" recoit sa place dans la liste, -1 si abandon
Next addEvent(std::vector<Event>& events, int& added) {
    added = -1;
    if (events.size() >= KEPT) {
        CardputerWifi::showAndWait("List full", "Delete an event first");
        return Next::Back;
    }
    const tm now = today();
    Event e{"", now.tm_year + 1900, now.tm_mon + 1, now.tm_mday};
    while (true) {
        Next next = typeName(e.name);
        if (next != Next::Done) return next;
        next = typeDate(e);
        if (next == Next::Menu) return next;
        if (next == Next::Done) break;
    }
    e.name.trim();
    events.push_back(e);
    sortEvents(events);
    for (size_t i = 0; i < events.size(); i++) {
        if (events[i].name == e.name && dateText(events[i]) == dateText(e)) added = i;
    }
    saveEvents(events);
    return Next::Back;
}

void drawList(const std::vector<Event>& events, int selected, int first) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        drawHeader("EVENTS", "");
        if (events.empty()) {
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString("No event yet", 120 + ox, 58 + oy);
        }
        for (int row = 0; row < VISIBLE && first + row < int(events.size()); row++) {
            const int i = first + row, y = 24 + row * ROW;
            if (i == selected) lcd.fillRect(4 + ox, y + oy, 232, 17, color());
            const long left = daysLeft(events[i]);
            lcd.setTextColor(i == selected ? BLACK : left < 0 ? DARKGREY : WHITE);
            String name = events[i].name;
            while (lcd.textWidth(name) > 130) name.remove(name.length() - 1);
            lcd.drawString(name, 10 + ox, y + 1 + oy);
            lcd.drawRightString(dateText(events[i]), 230 + ox, y + 1 + oy);
        }
        drawFooter(events.empty() ? "N : New" : "N : New   D : Delete");
    });
}

// La liste ; "shown" : evenement a montrer au retour
Next list(std::vector<Event>& events, int& shown) {
    int selected = shown, first = 0;
    bool redraw = true;
    while (true) {
        const int count = events.size();
        if (redraw) {
            redraw = false;
            selected = max(0, min(selected, count - 1));
            first = max(0, max(min(first, selected), selected - VISIBLE + 1));
            drawList(events, selected, first);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return Next::Back;
        if (keys.enter && count) {
            shown = selected;
            return Next::Back;
        }
        for (char c : keys.word) {
            if (isEscape(c)) return Next::Menu;
            if ((c == ';' || c == '.') && count) {
                selected = (selected + (c == ';' ? count - 1 : 1)) % count;
                redraw = true;
            } else if (c == 'n' || c == 'N') {
                int added;
                if (addEvent(events, added) == Next::Menu) return Next::Menu;
                if (added >= 0) selected = shown = added;
                redraw = true;
                break;
            } else if ((c == 'd' || c == 'D') && count) {
                events.erase(events.begin() + selected);
                saveEvents(events);
                redraw = true;
                break;
            } else if (c == 'h' || c == 'H') {
                if (help() == Next::Menu) return Next::Menu;
                redraw = true;
            }
        }
        delay(10);
    }
}

}  // namespace

void runDaysLeft() {
    openApp();
    if (!readClock()) return;
    std::vector<Event> events = loadEvents();
    int shown = 0;  // le prochain a venir
    while (shown + 1 < int(events.size()) && daysLeft(events[shown]) < 0) shown++;
    bool redraw = true;
    long drawnDay = 0;
    while (true) {
        const int count = events.size();
        const tm now = today();
        if (redraw || now.tm_yday != drawnDay) {  // le compte change a minuit
            redraw = false;
            drawnDay = now.tm_yday;
            shown = max(0, min(shown, count - 1));
            drawEvent(events, shown);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return;
        Next next = Next::Back;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if ((c == ',' || c == '/') && count) {
                shown = (shown + (c == '/' ? 1 : count - 1)) % count;
                redraw = true;
            } else if (c == 'l' || c == 'L') {
                next = list(events, shown);
                redraw = true;
            } else if (c == 'h' || c == 'H') {
                next = help();
                redraw = true;
            } else if (c == 'c' || c == 'C') {
                stepColor();
                redraw = true;
            }
        }
        if (next == Next::Menu) return;
        delay(10);
    }
}
