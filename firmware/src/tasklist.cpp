// TaskList : des listes d'elements a cocher. Un premier ecran pour les listes, un second pour les elements.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>

#include "apps.h"
#include "fonts_latin.h"
#include "i18n.h"
#include "player.h"
#include "tasks.h"
#include "widgets.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace {

using namespace Player;
using Tasks::Item;
using Tasks::List;

constexpr int ROWS = 5, ROW = 22, TOP = 25, MAX_NAME = 24, MAX_TEXT = 40;
constexpr uint16_t SOFT = DARKGREY, LINE = 0x3186;

// Texte raccourci avec "..." s'il depasse, sans couper un caractere UTF-8
String fit(String text, int width) {
    auto& lcd = M5Cardputer.Display;
    if (lcd.textWidth(text) <= width) return text;
    while (text.length() && lcd.textWidth(text + "...") > width) {
        int end = text.length() - 1;
        while (end > 0 && (text[end] & 0xC0) == 0x80) end--;
        text.remove(end);
    }
    return text + "...";
}

void header(const String& title, const String& right) {
    auto& lcd = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
    lcd.fillScreen(BLACK);
    lcd.setTextColor(color());
    lcd.drawString(title, 8 + x, 2 + y);
    lcd.setTextColor(SOFT);
    lcd.drawRightString(right, 184 + x, 2 + y);
    drawWifiIcon();
    lcd.drawFastHLine(x, 20 + y, 240, LINE);
}

void scrollbar(int first, int count) {
    if (count <= ROWS) return;
    auto& lcd = CardputerWifi::gfx();
    const int x = CardputerWifi::dx(), y = CardputerWifi::dy(), span = 108;
    lcd.drawFastVLine(237 + x, TOP + y, span, LINE);
    const int height = max(6, span * ROWS / count);
    lcd.fillRect(236 + x, TOP + y + (span - height) * first / (count - ROWS), 3, height, color());
}

String progress(const List& list) {
    int done = 0;
    for (const Item& item : list.items) done += item.done;
    return String(done) + " / " + String(list.items.size());
}

void drawLists(const std::vector<List>& lists, int selected, int first) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        header("TASKLIST", "");
        if (lists.empty()) {
            lcd.setTextColor(SOFT);
            lcd.drawCentreString(tr("No list"), 120 + x, 68 + y);
        }
        for (int row = 0; row < ROWS && first + row < int(lists.size()); row++) {
            const int index = first + row, top = TOP + row * ROW + y;
            const bool on = index == selected;
            if (on) lcd.fillRoundRect(3 + x, top, 231, 20, 4, color());
            lcd.setTextColor(on ? BLACK : WHITE);
            lcd.drawString(fit(lists[index].name, 150), 12 + x, top + 2);
            lcd.setTextColor(on ? BLACK : SOFT);
            lcd.drawRightString(progress(lists[index]), 228 + x, top + 2);
        }
        scrollbar(first, lists.size());
    });
}

// "order" : les elements a faire d'abord, puis les coches
void drawItems(const List& list, const std::vector<int>& order, int selected, int first) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
        header(fit(list.name, 120), progress(list));
        if (list.items.empty()) {
            lcd.setTextColor(SOFT);
            lcd.drawCentreString(tr("Empty list"), 120 + x, 68 + y);
        }
        for (int row = 0; row < ROWS && first + row < int(order.size()); row++) {
            const int index = first + row, top = TOP + row * ROW + y;
            const Item& item = list.items[order[index]];
            const bool on = index == selected;
            if (on) lcd.fillRoundRect(3 + x, top, 231, 20, 4, color());
            const uint16_t ink = on ? BLACK : item.done ? SOFT : WHITE;
            lcd.drawRect(10 + x, top + 4, 13, 13, ink);
            if (item.done) {
                lcd.drawWideLine(12 + x, top + 10, 15 + x, top + 13, 1.2f, ink);
                lcd.drawWideLine(15 + x, top + 13, 21 + x, top + 6, 1.2f, ink);
            }
            const String text = fit(item.text, 196);
            lcd.setTextColor(ink);
            lcd.drawString(text, 30 + x, top + 2);
            if (item.done) lcd.drawFastHLine(30 + x, top + 11, lcd.textWidth(text), ink);
        }
        scrollbar(first, order.size());
    });
}

// Oui / Non, Non par defaut ; vrai si on supprime
bool confirm(const String& title, const char* question, const String& name) {
    bool yes = false, redraw = true;
    CardputerWifi::clearEscape();
    for (;;) {
        if (redraw) {
            redraw = false;
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
                header(title, "");
                lcd.setTextColor(WHITE);
                lcd.drawCentreString(tr(question), 120 + x, 34 + y);
                lcd.setTextColor(color());
                lcd.drawCentreString(fit(name, 224), 120 + x, 56 + y);
                for (int k = 0; k < 2; k++) {
                    const int left = 60 + k * 70;
                    const bool on = yes == bool(k);
                    if (on) lcd.fillRoundRect(left + x, 90 + y, 50, 20, 4, color());
                    lcd.setTextColor(on ? BLACK : WHITE);
                    lcd.drawCentreString(tr(k ? "Yes" : "No"), left + 25 + x, 92 + y);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc || keys.del) return false;
        if (keys.enter) return yes;
        for (char c : keys.word) {
            if (c == ',' || c == '/') {
                yes = c == '/';
                redraw = true;
            }
        }
        delay(10);
    }
}

// La saisie d'un nom ; faux si on renonce (Esc, ou Del sur un champ vide)
bool input(const String& title, const char* label, String& value, int limit) {
    bool redraw = true;
    CardputerWifi::clearEscape();
    for (;;) {
        if (redraw) {
            redraw = false;
            String tail = value;  // la fin de la saisie reste visible
            while (M5Cardputer.Display.textWidth(tail + "_") > 214) {
                int from = 1;
                while (from < int(tail.length()) && (tail[from] & 0xC0) == 0x80) from++;
                tail.remove(0, from);
            }
            CardputerWifi::bufferedScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int x = CardputerWifi::dx(), y = CardputerWifi::dy();
                header(title, "");
                lcd.setTextColor(SOFT);
                lcd.drawString(tr(label), 8 + x, 38 + y);
                lcd.drawRoundRect(4 + x, 62 + y, 232, 22, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(tail + "_", 11 + x, 65 + y);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return false;
        if (keys.enter) {
            value.trim();
            return value.length();
        }
        if (keys.del) {
            if (!value.length()) return false;
            int end = value.length() - 1;
            while (end > 0 && (value[end] & 0xC0) == 0x80) end--;
            value.remove(end);
            redraw = true;
        }
        for (char c : keys.word) {
            if (c >= ' ' && int(value.length()) < limit) {
                value += c;
                redraw = true;
            }
        }
        delay(10);
    }
}

// L'aide, jusqu'a Del ou Fn + Aa ; faux si Esc (retour au menu)
bool help(const char* const* lines, int count) {
    int first = drawHelp(lines, count, 0);
    for (;;) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return false;
        if (keys.del) return true;
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) return true;
            if (c == ';') first = drawHelp(lines, count, first - 1);
            if (c == '.') first = drawHelp(lines, count, first + 1);
        }
        delay(10);
    }
}

void keep(const std::vector<List>& lists) {
    if (!Tasks::save(lists)) CardputerWifi::showAndWait("TaskList", "Cannot write on the card");
}

// L'interieur d'une liste ; faux si on retourne au menu
bool openList(std::vector<List>& lists, int at) {
    static const char* const HELP[] = {"Up / Down : Choose", "Space : Check", "N : New item", "D : Delete",
                                       "Del : Go back", "Esc : Menu"};
    List& list = lists[at];
    int selected = 0, first = 0;
    bool redraw = true;
    std::vector<int> order;
    CardputerWifi::clearEscape();
    for (;;) {
        if (redraw) {
            redraw = false;
            order.clear();
            for (int done = 0; done < 2; done++) {
                for (int i = 0; i < int(list.items.size()); i++) {
                    if (list.items[i].done == bool(done)) order.push_back(i);
                }
            }
            selected = max(0, min(selected, int(order.size()) - 1));
            first = max(0, max(min(first, selected), selected - ROWS + 1));
            drawItems(list, order, selected, first);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) return false;
        if (keys.del) return true;
        const int count = order.size();
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (!help(HELP, 6)) return false;
            } else if (c == 'n' || c == 'N') {
                String text;
                if (count < Tasks::MAX_ITEMS && input(list.name, N_("New item :"), text, MAX_TEXT)) {
                    list.items.push_back({text, false});
                    keep(lists);
                    selected = 0;
                    for (const Item& item : list.items) selected += !item.done;
                    selected--;  // le nouveau : le dernier a faire
                }
                CardputerWifi::clearEscape();
            } else if (count && (c == ';' || c == '.')) {
                selected = (selected + (c == ';' ? count - 1 : 1)) % count;
            } else if (count && c == ' ') {
                list.items[order[selected]].done = !list.items[order[selected]].done;
                keep(lists);
            } else if (count && (c == 'd' || c == 'D')) {
                if (confirm(list.name, N_("Delete this item ?"), list.items[order[selected]].text)) {
                    list.items.erase(list.items.begin() + order[selected]);
                    keep(lists);
                }
                CardputerWifi::clearEscape();
            } else {
                continue;
            }
            redraw = true;
            break;
        }
        delay(10);
    }
}

}  // namespace

void runTaskList() {
    static const char* const HELP[] = {"Up / Down : Choose", "Enter : Open", "N : New list", "D : Delete",
                                       "Esc : Menu"};
    Widgets::openApp();
    M5Cardputer.Display.setFont(&Fonts::small);  // les largeurs de texte sont mesurees avec elle
    if (!CardputerWifi::beginSD()) {
        CardputerWifi::showAndWait("No SD card", "Insert a card");
        return;
    }
    std::vector<List> lists = Tasks::load();
#if ZAB_CAPTURE
    // Une liste factice pour les captures d'ecran, sans toucher aux vraies listes de la carte
    if (lists.empty()) lists.push_back({"Groceries", {{"Bread", false}, {"Milk", true}, {"Eggs", false}}});
#endif
    int selected = 0, first = 0;
    bool redraw = true;
    CardputerWifi::clearEscape();
    for (;;) {
        const int count = lists.size();
        if (redraw) {
            redraw = false;
            selected = max(0, min(selected, count - 1));
            first = max(0, max(min(first, selected), selected - ROWS + 1));
            drawLists(lists, selected, first);
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc || keys.del) return;
        if (keys.enter && count) {
            if (!openList(lists, selected)) return;
            CardputerWifi::clearEscape();
            redraw = true;
            continue;
        }
        for (char c : keys.word) {
            if (c == CardputerWifi::HELP_KEY) {
                if (!help(HELP, 5)) return;
            } else if (c == 'n' || c == 'N') {
                String name;
                if (count < Tasks::MAX_LISTS && input("TASKLIST", N_("New list :"), name, MAX_NAME)) {
                    lists.push_back({name, {}});
                    keep(lists);
                    selected = lists.size() - 1;
                }
                CardputerWifi::clearEscape();
            } else if (count && (c == ';' || c == '.')) {
                selected = (selected + (c == ';' ? count - 1 : 1)) % count;
            } else if (count && (c == 'd' || c == 'D')) {
                if (confirm("TASKLIST", N_("Delete this list ?"), lists[selected].name)) {
                    lists.erase(lists.begin() + selected);
                    keep(lists);
                }
                CardputerWifi::clearEscape();
            } else {
                continue;
            }
            redraw = true;
            break;
        }
        delay(10);
    }
}
