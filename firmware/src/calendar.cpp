// Calendar : un mois en grille, les evenements d'un jour, ceux a venir. Les
// donnees sont dans agenda.cpp, partagees avec l'assistant.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <algorithm>
#include <vector>

#include "agenda.h"
#include "apps.h"
#include "dates.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;
using Agenda::Entry;

constexpr int VISIBLE = 5, ROW = 18;
constexpr uint16_t DIM_INK = 0x4208;
const char* const MONTHS[] = {"January", "February", "March",     "April",   "May",      "June",
                              "July",    "August",   "September", "October", "November", "December"};

struct Date {
    int year, month, day;
};

Date now() {
    const tm t = Dates::today();
    return {t.tm_year + 1900, t.tm_mon + 1, t.tm_mday};
}

// "days" jours plus loin (ou plus tot)
Date shifted(Date d, int days) {
    tm t = {};
    t.tm_year = d.year - 1900;
    t.tm_mon = d.month - 1;
    t.tm_mday = d.day + days;
    t.tm_hour = 12;
    t.tm_isdst = -1;
    mktime(&t);
    return {t.tm_year + 1900, t.tm_mon + 1, t.tm_mday};
}

Date monthShifted(Date d, int months) {
    const int count = d.year * 12 + d.month - 1 + months;
    d.year = count / 12;
    d.month = count % 12 + 1;
    d.day = min(d.day, Dates::monthDays(d.year, d.month));
    return d;
}

bool help() {  // vrai : retour au menu demande
    static const char* const LINES[] = {
        "Left / Right : Other day",
        "Up / Down : Other week",
        "[ / ] : Other month",
        "T : Today",
        "Enter : Events of the day",
        "L : Coming events",
        "N : New event",
        "List : D delete",
        "List : Up / Down select",
        "Time : empty = all day",
        "Y : Every year",
        "Name : Fn + H help",
        "Del : Back",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return false;
        for (char c : keys.word) {
            if (isEscape(c)) return true;
            if (c == 'h' || c == 'H') return false;
            scrollHelp(c);
        }
        delay(10);
    }
}

void drawMonth(const std::vector<Entry>& entries, const Date& selected) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        drawHeader("CALENDAR", String(MONTHS[selected.month - 1]).substring(0, 3) + " " + selected.year);
        static const char* const WEEK[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};
        lcd.setTextColor(DARKGREY);
        for (int i = 0; i < 7; i++) lcd.drawCentreString(WEEK[i], 18 + i * 34 + ox, 22 + oy);
        const Date today = now();
        // Colonne du premier du mois, lundi a gauche (le 1er janvier 2024 en etait un)
        const int first =
            (Dates::dayNumber(selected.year, selected.month, 1) - Dates::dayNumber(2024, 1, 1) + 7000) % 7;
        const int days = Dates::monthDays(selected.year, selected.month);
        for (int day = 1; day <= days; day++) {
            const int cell = first + day - 1;
            const int x = 2 + (cell % 7) * 34, y = 37 + (cell / 7) * 13;
            const bool chosen = day == selected.day;
            if (chosen) lcd.fillRect(x + ox, y + oy, 32, 13, color());
            else if (day == today.day && selected.month == today.month && selected.year == today.year) {
                lcd.drawRect(x + ox, y + oy, 32, 13, color());
            }
            lcd.setTextColor(chosen ? BLACK : WHITE);
            lcd.setFont(&fonts::Font0);
            lcd.drawCentreString(String(day), x + 15 + ox, y + 3 + oy);
            lcd.setFont(&fonts::Font2);
            for (const Entry& e : entries) {
                if (!Agenda::fallsOn(e, selected.year, selected.month, day)) continue;
                lcd.fillRect(x + 25 + ox, y + 2 + oy, 4, 4, chosen ? BLACK : color());
                break;
            }
        }
        drawFooter("Enter : Day   N : New");
    });
}

String timeText(int minutes) {
    if (minutes < 0) return "";
    char text[6];
    snprintf(text, sizeof(text), "%02d:%02d", minutes / 60, minutes % 60);
    return text;
}

// Saisie du nom. false : abandon
bool typeName(String& name, bool& leave) {
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader("NEW EVENT", String(name.length()) + " / " + String(Agenda::MAX_NAME));
                lcd.setTextColor(DARKGREY);
                lcd.drawString("Name of the event", 8 + ox, 34 + oy);
                lcd.drawRoundRect(4 + ox, 56 + oy, 232, 28, 4, color());
                lcd.setTextColor(WHITE);
                String shown = name + "_";
                while (lcd.textWidth(shown) > 220) shown.remove(0, 1);
                lcd.drawString(shown, 12 + ox, 62 + oy);
                lcd.setTextColor(DARKGREY);
                lcd.drawString("Enter : Next", 8 + ox, 119 + oy);
                lcd.drawRightString("Fn + H : Help", 232 + ox, 119 + oy);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) {
            leave = true;
            return false;
        }
        if (keys.del) {
            if (!name.length()) return false;
            name.remove(name.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (fn && (c == 'h' || c == 'H')) {
                if (help()) {
                    leave = true;
                    return false;
                }
            } else if (name.length() < Agenda::MAX_NAME && c != ';') {
                name += c;
            }
            redraw = true;
        }
        String trimmed = name;
        trimmed.trim();
        if (keys.enter && trimmed.length()) return true;
        delay(10);
    }
}

// Heure (facultative) et repetition. false : abandon
bool typeDetails(Entry& e, bool& leave) {
    String digits;
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader("NEW EVENT", String(e.day) + "/" + e.month + "/" + e.year);
                String text = digits;
                while (text.length() < 4) text += '-';
                lcd.setTextColor(DARKGREY);
                lcd.drawString("Time", 20 + ox, 42 + oy);
                lcd.setTextColor(WHITE);
                lcd.drawString(digits.length() ? text.substring(0, 2) + " : " + text.substring(2) : String("All day"),
                               130 + ox, 42 + oy);
                lcd.setTextColor(DARKGREY);
                lcd.drawString("Y : Every year", 20 + ox, 72 + oy);
                lcd.setTextColor(e.yearly ? color() : WHITE);
                lcd.drawString(e.yearly ? "Yes" : "No", 130 + ox, 72 + oy);
                drawFooter("Enter : Save");
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) {
            if (!digits.length()) return false;
            digits.remove(digits.length() - 1);
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) {
                leave = true;
                return false;
            }
            if (isdigit((unsigned char)c) && digits.length() < 4) digits += c;
            if (c == 'y' || c == 'Y') e.yearly = !e.yearly;
            redraw = true;
        }
        if (keys.enter) {
            e.minutes = -1;
            if (digits.length()) {
                while (digits.length() < 4) digits = digits.length() < 2 ? "0" + digits : digits + "0";
                e.minutes = min(23, int(digits.substring(0, 2).toInt())) * 60 + min(59, int(digits.substring(2).toInt()));
            }
            return true;
        }
        delay(10);
    }
}

// Nouvel evenement a la date choisie. Vrai : retour au menu demande
bool create(const Date& date) {
    bool leave = false;
    Entry e{0, "", date.year, date.month, date.day, -1, false, false};
    while (typeName(e.name, leave)) {
        if (typeDetails(e, leave)) {
            e.name.trim();
            if (!Agenda::add(e)) CardputerWifi::showAndWait("Calendar", "Not saved : list full ?");
            return false;
        }
        if (leave) break;
    }
    return leave;
}

// Les evenements d'un jour ("day"), ou ceux a venir (nullptr). Vrai : menu
bool list(const Date* day) {
    int selected = 0, first = 0;
    bool redraw = true;
    std::vector<Entry> shown;
    while (true) {
        if (redraw) {
            redraw = false;
            shown.clear();
            for (const Entry& e : Agenda::load()) {
                if (day ? Agenda::fallsOn(e, day->year, day->month, day->day) : Agenda::daysUntil(e) >= 0) {
                    shown.push_back(e);
                }
            }
            std::sort(shown.begin(), shown.end(), [](const Entry& a, const Entry& b) {
                const long x = Agenda::daysUntil(a), y = Agenda::daysUntil(b);
                return x != y ? x < y : a.minutes < b.minutes;
            });
            selected = max(0, min(selected, int(shown.size()) - 1));
            first = max(0, max(min(first, selected), selected - VISIBLE + 1));
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader(day ? "DAY" : "COMING", day ? String(day->day) + "/" + day->month : String());
                if (shown.empty()) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString("No event", 120 + ox, 58 + oy);
                }
                for (int row = 0; row < VISIBLE && first + row < int(shown.size()); row++) {
                    const int i = first + row, y = 24 + row * ROW;
                    const Entry& e = shown[i];
                    if (i == selected) lcd.fillRect(4 + ox, y + oy, 232, 17, color());
                    lcd.setTextColor(i == selected ? BLACK : WHITE);
                    String when = timeText(e.minutes);
                    if (!day) {
                        const long left = Agenda::daysUntil(e);
                        when = left == 0 ? String("Today") : String("in ") + left + " d";
                    }
                    String name = plainText(e.name);
                    while (lcd.textWidth(name) > 222 - lcd.textWidth(when)) name.remove(name.length() - 1);
                    lcd.drawString(name, 10 + ox, y + 1 + oy);
                    lcd.drawRightString(when, 230 + ox, y + 1 + oy);
                }
                drawFooter(shown.empty() ? "N : New" : "N : New   D : Delete");
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return false;
        for (char c : keys.word) {
            if (isEscape(c)) return true;
            if ((c == ';' || c == '.') && shown.size()) {
                selected = (selected + (c == ';' ? shown.size() - 1 : 1)) % shown.size();
            } else if (c == 'n' || c == 'N') {
                if (create(day ? *day : now())) return true;
            } else if ((c == 'd' || c == 'D') && shown.size()) {
                Agenda::remove(shown[selected].id);
            } else if (c == 'h' || c == 'H') {
                if (help()) return true;
            }
            redraw = true;
        }
        delay(10);
    }
}

}  // namespace

void runCalendar() {
    openApp();
    if (!Dates::readClock("Calendar")) return;
    Date selected = now();
    std::vector<Entry> entries = Agenda::load();
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            drawMonth(entries, selected);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return;
        bool reload = false, leave = false;
        if (keys.enter) {
            leave = list(&selected);
            reload = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) return;
            redraw = true;
            if (c == ',') selected = shifted(selected, -1);
            else if (c == '/') selected = shifted(selected, 1);
            else if (c == ';') selected = shifted(selected, -7);
            else if (c == '.') selected = shifted(selected, 7);
            else if (c == '[') selected = monthShifted(selected, -1);
            else if (c == ']') selected = monthShifted(selected, 1);
            else if (c == 't' || c == 'T') selected = now();
            else if (c == 'c' || c == 'C') stepColor();
            else if (c == 'n' || c == 'N') {
                leave = create(selected);
                reload = true;
            } else if (c == 'l' || c == 'L') {
                leave = list(nullptr);
                reload = true;
            } else if (c == 'h' || c == 'H') {
                leave = help();
            }
        }
        if (leave) return;
        if (reload) {
            entries = Agenda::load();
            redraw = true;
        }
        delay(10);
    }
}
