// Calendar : un mois en grille, les evenements d'un jour, ceux a venir. Les
// donnees sont dans agenda.cpp, partagees avec l'assistant.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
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

constexpr int VISIBLE = 6, ROW = 18;
constexpr uint16_t DIM_INK = 0x4208;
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
        "List : Enter : edit",
        "List : D delete",
        "List : Up / Down select",
        "New : Up / Down : field",
        "New : Space : switch",
        "New : Enter : save",
        "New : Fn + . : dot in title",
        "Del : Back",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return false;
        for (char c : keys.word) {
            if (isEscape(c)) return true;
            if (c == CardputerWifi::HELP_KEY) return false;
            scrollHelp(c);
        }
        delay(10);
    }
}

void drawMonth(const std::vector<Entry>& entries, const Date& selected) {
    // Calcule une seule fois : le dessin ci-dessous est rejoue pour chaque bande
    const Date today = now();
    // Colonne du premier du mois, lundi a gauche (le 1er janvier 2024 en etait un)
    const int first = (Dates::dayNumber(selected.year, selected.month, 1) - Dates::dayNumber(2024, 1, 1) + 7000) % 7;
    const int days = Dates::monthDays(selected.year, selected.month);
    bool marked[32] = {};  // les jours qui ont au moins un evenement
    for (int day = 1; day <= days; day++) {
        for (const Entry& e : entries) {
            if (!Agenda::fallsOn(e, selected.year, selected.month, day)) continue;
            marked[day] = true;
            break;
        }
    }
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        drawHeader("CALENDAR", I18n::monthYear(selected.month - 1, selected.year));
        lcd.setTextColor(DARKGREY);
        for (int i = 0; i < 7; i++) lcd.drawCentreString(I18n::weekday((i + 1) % 7), 18 + i * 34 + ox, 22 + oy);
        for (int day = 1; day <= days; day++) {
            const int cell = first + day - 1;
            const int x = 2 + (cell % 7) * 34, y = 37 + (cell / 7) * 16;
            const bool chosen = day == selected.day;
            if (chosen) lcd.fillRect(x + ox, y + oy, 32, 15, color());
            else if (day == today.day && selected.month == today.month && selected.year == today.year) {
                lcd.drawRect(x + ox, y + oy, 32, 15, color());
            }
            lcd.setTextColor(chosen ? BLACK : WHITE);
            lcd.setFont(&fonts::Font0);
            lcd.drawCentreString(String(day), x + 15 + ox, y + 4 + oy);
            lcd.setFont(&Fonts::small);
            if (marked[day]) lcd.fillRect(x + 25 + ox, y + 2 + oy, 4, 4, chosen ? BLACK : color());
        }
    });
}

String timeText(int minutes) {
    if (minutes < 0) return "";
    char text[6];
    snprintf(text, sizeof(text), "%02d:%02d", minutes / 60, minutes % 60);
    return text;
}

// ================================================================== Nouvel evenement

enum Field { TITLE, START_DATE, START_TIME, END_DATE, END_TIME, ALL_DAY, YEARLY, ALARM, BEFORE_60, BEFORE_30, BEFORE_15, BEFORE_5 };

struct Form {
    String name, typed;  // "typed" : les chiffres en cours dans une date ou une heure
    Date start, end;
    int startAt, endAt;  // minutes depuis minuit
    bool allDay = false, yearly = false, endTouched = false;
    int length = 60, days = 0;  // duree gardee quand la fin suit le debut : minutes, ou jours pour la journee
    const char* header = "NEW EVENT";
    uint8_t alarm = 0;
    Field focus = TITLE;
};

long dayOf(const Date& d) { return Dates::dayNumber(d.year, d.month, d.day); }

// La fin suit le debut tant qu'on n'y a pas touche ; elle ne le precede jamais
void fixEnd(Form& f) {
    const bool before = dayOf(f.end) < dayOf(f.start) ||
                        (!f.allDay && dayOf(f.end) == dayOf(f.start) && f.endAt < f.startAt);
    if (f.endTouched && !before) return;
    f.endAt = (f.startAt + f.length) % (24 * 60);
    f.end = shifted(f.start, f.allDay ? f.days : (f.startAt + f.length) / (24 * 60));
}

bool isDate(Field field) { return field == START_DATE || field == END_DATE; }
bool isTime(Field field) { return field == START_TIME || field == END_TIME; }

// Les chiffres tapes deviennent la date ou l'heure du champ ; ce qui manque garde son ancienne valeur
void commit(Form& f) {
    const String d = f.typed;
    f.typed = "";
    if (!d.length()) return;
    if (isDate(f.focus)) {
        Date& date = f.focus == START_DATE ? f.start : f.end;
        const int day = d.substring(0, 2).toInt();
        if (d.length() > 2) date.month = constrain(int(d.substring(2, 4).toInt()), 1, 12);
        if (d.length() >= 8) date.year = constrain(int(d.substring(4).toInt()), 2000, 2099);
        else if (d.length() == 6) date.year = 2000 + d.substring(4).toInt();
        date.day = constrain(day, 1, Dates::monthDays(date.year, date.month));
    } else {
        int hours = d.substring(0, 2).toInt(), minutes = d.length() > 2 ? d.substring(2).toInt() : 0;
        if (d.length() == 3 && hours > 23) {  // "930" : 9 h 30
            hours = d.substring(0, 1).toInt();
            minutes = d.substring(1).toInt();
        } else if (d.length() == 3) {
            minutes *= 10;
        }
        (f.focus == START_TIME ? f.startAt : f.endAt) = min(23, hours) * 60 + min(59, minutes);
    }
    if (f.focus == END_DATE || f.focus == END_TIME) f.endTouched = true;
    fixEnd(f);
}

// Les champs affiches, dans l'ordre : sans heures pour la journee, les delais seulement avec l'alarme
std::vector<Field> fields(const Form& f) {
    std::vector<Field> shown = {TITLE, START_DATE};
    if (!f.allDay) shown.push_back(START_TIME);
    shown.push_back(END_DATE);
    if (!f.allDay) shown.push_back(END_TIME);
    for (Field field : {ALL_DAY, YEARLY, ALARM}) shown.push_back(field);
    if (f.alarm & Agenda::ALARM_ON && !f.allDay) {  // la journee sonne une fois, a 9 h
        for (Field field : {BEFORE_60, BEFORE_30, BEFORE_15, BEFORE_5}) shown.push_back(field);
    }
    return shown;
}

// Haut du bloc d'un champ dans la page, son libelle compris
int topOf(Field field) {
    static const int TOPS[] = {0, 44, 44, 88, 88, 134, 157, 180, 203, 224, 245, 266};
    return TOPS[field];
}
int heightOf(Field field) { return field <= END_TIME ? 44 : 21; }

// Les chiffres tapes dans leur masque : les "/" et ":" se placent seuls
String masked(const String& typed, const char* mask) {
    String out = mask;
    size_t at = 0;
    for (size_t i = 0; i < out.length() && at < typed.length(); i++) {
        if (out[i] == '-') out.setCharAt(i, typed[at++]);
    }
    return out;
}

void drawForm(const Form& f, int scroll, int total) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillScreen(BLACK);
        lcd.setFont(&Fonts::small);
        const int top = 24 - scroll;
        auto label = [&](const char* text, int y) {
            lcd.setTextColor(DARKGREY);
            lcd.drawString(tr(text), 8 + ox, y + oy);
        };
        auto box = [&](int x, int y, int width, String value, bool focus, bool cursor) {
            lcd.drawRoundRect(x + ox, y + oy, width, 20, 4, focus ? color() : DIM_INK);
            while (lcd.textWidth(value) > width - 16) value.remove(0, 1);
            lcd.setTextColor(WHITE);
            lcd.drawString(value, x + 7 + ox, y + 2 + oy);
            if (focus && cursor) lcd.drawFastVLine(x + 9 + lcd.textWidth(value) + ox, y + 4 + oy, 12, color());
        };
        auto dateRow = [&](const char* title, Field date, Field time, const Date& d, int minutes) {
            const int y = top + topOf(date);
            label(title, y);
            char text[12];
            snprintf(text, sizeof(text), "%02d/%02d/%04d", d.day, d.month, d.year);
            const bool typing = f.typed.length();
            box(4, y + 18, 132, f.focus == date && typing ? masked(f.typed, "--/--/----") : String(text), f.focus == date,
                true);
            if (f.allDay) return;
            box(144, y + 18, 86, f.focus == time && typing ? masked(f.typed, "--:--") : timeText(minutes),
                f.focus == time, true);
        };
        auto toggle = [&](Field field, const char* text, bool on, int indent) {
            const int y = top + topOf(field);
            if (f.focus == field) lcd.drawRoundRect(3 + ox, y + oy, 229, 20, 4, color());
            lcd.setTextColor(WHITE);
            lcd.drawString(tr(text), 8 + indent + ox, y + 2 + oy);
            lcd.fillRoundRect(192 + ox, y + 3 + oy, 32, 14, 7, on ? color() : DIM_INK);
            lcd.fillCircle((on ? 216 : 199) + ox, y + 9 + oy, 5, WHITE);
        };
        label(N_("Title :"), top);
        box(4, top + 18, 228, f.name, f.focus == TITLE, true);
        dateRow(N_("Start date :"), START_DATE, START_TIME, f.start, f.startAt);
        dateRow(N_("End date :"), END_DATE, END_TIME, f.end, f.endAt);
        toggle(ALL_DAY, N_("All day :"), f.allDay, 0);
        toggle(YEARLY, N_("Every year :"), f.yearly, 0);
        toggle(ALARM, N_("Alarm :"), f.alarm & Agenda::ALARM_ON, 0);
        if (f.alarm & Agenda::ALARM_ON && !f.allDay) {
            toggle(BEFORE_60, N_("1 hour before"), f.alarm & Agenda::ALARM_60, 12);
            toggle(BEFORE_30, N_("30 minutes before"), f.alarm & Agenda::ALARM_30, 12);
            toggle(BEFORE_15, N_("15 minutes before"), f.alarm & Agenda::ALARM_15, 12);
            toggle(BEFORE_5, N_("5 minutes before"), f.alarm & Agenda::ALARM_5, 12);
        }
        drawHeader(f.header, String());  // en dernier : la page defile dessous
        lcd.drawFastVLine(236 + ox, 24 + oy, 108, DIM_INK);
        const int bar = max(12, 108 * 111 / total);
        lcd.fillRect(235 + ox, 24 + (108 - bar) * scroll / max(1, total - 111) + oy, 3, bar, color());
    });
}

// Un interrupteur
void flip(Form& f) {
    switch (f.focus) {
        case ALL_DAY:
            f.allDay = !f.allDay;
            fixEnd(f);
            break;
        case YEARLY: f.yearly = !f.yearly; break;
        case ALARM: f.alarm ^= Agenda::ALARM_ON; break;
        case BEFORE_60: f.alarm ^= Agenda::ALARM_60; break;
        case BEFORE_30: f.alarm ^= Agenda::ALARM_30; break;
        case BEFORE_15: f.alarm ^= Agenda::ALARM_15; break;
        case BEFORE_5: f.alarm ^= Agenda::ALARM_5; break;
        default: break;
    }
}

// Le formulaire : nouvel evenement a la date choisie, ou modification de "old". Vrai : retour au menu demande
bool edit(const Date& date, const Entry* old) {
    Form f;
    f.start = f.end = date;
    f.startAt = min(23, Dates::today().tm_hour + 1) * 60;  // la prochaine heure pleine
    if (old) {
        f.header = "EDIT EVENT";
        f.name = old->name;
        f.start = {old->year, old->month, old->day};
        f.allDay = old->minutes < 0;
        if (!f.allDay) f.startAt = old->minutes;
        f.yearly = old->yearly;
        f.alarm = old->alarm;
        f.days = old->span;
        // Sans heure de fin (ajout a la voix, Google) : une heure
        const int length = old->span * 24 * 60 + old->end - f.startAt;
        if (!f.allDay && length > 0 && (old->span || old->end)) f.length = length;
    }
    fixEnd(f);
    int scroll = 0;
    bool redraw = true;
    while (true) {
        const std::vector<Field> shown = fields(f);
        const int total = topOf(shown.back()) + heightOf(shown.back());
        if (redraw) {
            redraw = false;
            // Le champ choisi reste entierement visible
            const int top = topOf(f.focus), bottom = top + heightOf(f.focus);
            scroll = max(min(scroll, top), bottom - 111);
            scroll = max(0, min(scroll, total - 111));
            drawForm(f, scroll, total);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) return true;
        int move = keys.tab ? 1 : 0;
        if (keys.del) {
            if (f.typed.length()) f.typed.remove(f.typed.length() - 1);
            else if (f.focus == TITLE && f.name.length()) dropLast(f.name);
            else if (f.focus == TITLE) return false;  // rien de saisi : on renonce
            redraw = true;
        }
        for (char c : keys.word) {
            redraw = true;
            const bool dot = f.focus == TITLE && fn && c == '.';  // Fn + . : un point dans le titre
            if (c == CardputerWifi::HELP_KEY) {
                if (help()) return true;
            } else if ((c == ';' || c == '.') && !dot) {
                move = c == '.' ? 1 : -1;
            } else if (f.focus == TITLE) {
                if (c >= ' ' && f.name.length() < Agenda::MAX_NAME) f.name += c;
            } else if (isEscape(c)) {
                return true;
            } else if (isDate(f.focus) || isTime(f.focus)) {
                if (isdigit((unsigned char)c) && f.typed.length() < (isDate(f.focus) ? 8u : 4u)) f.typed += c;
            } else if (c == ' ') {
                flip(f);
            }
        }
        if (move) {
            commit(f);
            const std::vector<Field> now_ = fields(f);
            int at = 0;
            for (size_t i = 0; i < now_.size(); i++) {
                if (now_[i] == f.focus) at = i;
            }
            f.focus = now_[(at + now_.size() + move) % now_.size()];
            redraw = true;
        }
        if (keys.enter) {
            commit(f);
            String name = f.name;
            name.trim();
            if (!name.length()) {
                f.focus = TITLE;
                redraw = true;
            } else {
                Entry e{0, name, f.start.year, f.start.month, f.start.day, f.allDay ? -1 : f.startAt, f.yearly, false,
                        uint16_t(constrain(dayOf(f.end) - dayOf(f.start), 0L, 366L)), int16_t(f.allDay ? 0 : f.endAt),
                        uint8_t(f.alarm & Agenda::ALARM_ON ? f.alarm : 0)};
                // Modifie, un rendez-vous de Google devient local : la synchronisation ne l'ecrasera pas
                if (old) e.id = old->id;
                if (!(old ? Agenda::update(e) : Agenda::add(e))) {
                    CardputerWifi::showAndWait("Calendar", "Not saved : list full ?");
                }
                return false;
            }
        }
        delay(10);
    }
}

// Avant de supprimer : "No" choisi d'office, Gauche / Droite change, Entree valide
bool confirmDelete(const Entry& e) {
    bool yes = false, redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader("CALENDAR", String());
                lcd.setTextColor(WHITE);
                lcd.drawCentreString(tr("Delete this event ?"), 120 + ox, 34 + oy);
                String name = plainText(e.name);
                while (lcd.textWidth(name) > 224) dropLast(name);
                lcd.setTextColor(color());
                lcd.drawCentreString(name, 120 + ox, 58 + oy);
                for (int i = 0; i < 2; i++) {
                    const int x = 44 + i * 84;
                    const bool chosen = yes == (i == 1);
                    if (chosen) lcd.fillRoundRect(x + ox, 92 + oy, 68, 24, 5, color());
                    else lcd.drawRoundRect(x + ox, 92 + oy, 68, 24, 5, DIM_INK);
                    lcd.setTextColor(chosen ? BLACK : WHITE);
                    lcd.drawCentreString(tr(i ? "Yes" : "No"), x + 34 + ox, 96 + oy);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.esc) return false;
        if (keys.enter) return yes;
        for (char c : keys.word) {
            if (c == ',' || c == '/') yes = c == '/', redraw = true;
            else if (isEscape(c)) return false;
        }
        delay(10);
    }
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
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillScreen(BLACK);
                drawHeader(day ? "DAY" : "COMING", day ? String(day->day) + "/" + day->month : String());
                if (shown.empty()) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString(tr("No event"), 120 + ox, 58 + oy);
                }
                for (int row = 0; row < VISIBLE && first + row < int(shown.size()); row++) {
                    const int i = first + row, y = 24 + row * ROW;
                    const Entry& e = shown[i];
                    if (i == selected) lcd.fillRect(4 + ox, y + oy, 232, 17, color());
                    lcd.setTextColor(i == selected ? BLACK : WHITE);
                    String when = timeText(e.minutes);
                    if (!day) {
                        const long left = Agenda::daysUntil(e);
                        char in[24];
                        snprintf(in, sizeof(in), tr("in %d d"), int(left));
                        when = left == 0 ? String(tr("Today")) : String(in);
                    }
                    String name = plainText(e.name);
                    while (lcd.textWidth(name) > 222 - lcd.textWidth(when)) dropLast(name);
                    lcd.drawString(name, 10 + ox, y + 1 + oy);
                    lcd.drawRightString(when, 230 + ox, y + 1 + oy);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return false;
        if (keys.enter && shown.size()) {
            const Entry old = shown[selected];
            if (edit(day ? *day : now(), &old)) return true;
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) return true;
            if ((c == ';' || c == '.') && shown.size()) {
                selected = (selected + (c == ';' ? shown.size() - 1 : 1)) % shown.size();
            } else if (c == 'n' || c == 'N') {
                if (edit(day ? *day : now(), nullptr)) return true;
            } else if ((c == 'd' || c == 'D') && shown.size()) {
                if (confirmDelete(shown[selected])) Agenda::remove(shown[selected].id);
            } else if (c == CardputerWifi::HELP_KEY) {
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
                leave = edit(selected, nullptr);
                reload = true;
            } else if (c == 'l' || c == 'L') {
                leave = list(nullptr);
                reload = true;
            } else if (c == CardputerWifi::HELP_KEY) {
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
