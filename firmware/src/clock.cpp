// Horloge mondiale : heure prise sur Internet (NTP), puis convertie avec la regle
// de fuseau et d'heure d'ete de chaque ville.
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <time.h>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

struct Place {
    uint8_t continent;
    const char* country;
    const char* city;
    const char* zone;  // regle POSIX : decalage inverse, puis dates de l'heure d'ete
};

const char* const CONTINENTS[] = {"Europe", "Africa", "Asia", "Oceania",
                                  "North America", "South America"};
constexpr int CONTINENT_COUNT = sizeof(CONTINENTS) / sizeof(CONTINENTS[0]);

#define EU_CENTRAL "CET-1CEST,M3.5.0,M10.5.0/3"
#define US_EASTERN "EST5EDT,M3.2.0,M11.1.0"

const Place PLACES[] = {
    {0, "France", "Paris", EU_CENTRAL},
    {0, "Belgium", "Brussels", EU_CENTRAL},
    {0, "Switzerland", "Zurich", EU_CENTRAL},
    {0, "Germany", "Berlin", EU_CENTRAL},
    {0, "Italy", "Rome", EU_CENTRAL},
    {0, "Spain", "Madrid", EU_CENTRAL},
    {0, "United Kingdom", "London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {0, "Portugal", "Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"},
    {0, "Iceland", "Reykjavik", "GMT0"},
    {0, "Greece", "Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {0, "Turkey", "Istanbul", "<+03>-3"},
    {0, "Russia", "Moscow", "MSK-3"},
    {1, "Senegal", "Dakar", "GMT0"},
    {1, "Algeria", "Algiers", "CET-1"},
    {1, "Tunisia", "Tunis", "CET-1"},
    {1, "Nigeria", "Lagos", "WAT-1"},
    {1, "Egypt", "Cairo", "EET-2EEST,M4.5.5/0,M10.5.4/24"},
    {1, "South Africa", "Johannesburg", "SAST-2"},
    {1, "Kenya", "Nairobi", "EAT-3"},
    {1, "Reunion", "Saint-Denis", "<+04>-4"},
    {2, "Israel", "Jerusalem", "IST-2IDT,M3.4.4/26,M10.5.0"},
    {2, "Saudi Arabia", "Riyadh", "<+03>-3"},
    {2, "Emirates", "Dubai", "<+04>-4"},
    {2, "India", "New Delhi", "IST-5:30"},
    {2, "Nepal", "Kathmandu", "<+0545>-5:45"},
    {2, "Thailand", "Bangkok", "<+07>-7"},
    {2, "Vietnam", "Hanoi", "<+07>-7"},
    {2, "China", "Beijing", "CST-8"},
    {2, "Singapore", "Singapore", "<+08>-8"},
    {2, "South Korea", "Seoul", "KST-9"},
    {2, "Japan", "Tokyo", "JST-9"},
    {3, "Australia", "Perth", "AWST-8"},
    {3, "Australia", "Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
    {3, "Australia", "Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {3, "New Caledonia", "Noumea", "<+11>-11"},
    {3, "New Zealand", "Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {3, "French Polynesia", "Tahiti", "<-10>10"},
    {4, "Canada", "Montreal", US_EASTERN},
    {4, "Guadeloupe", "Pointe-a-Pitre", "AST4"},
    {4, "USA", "New York", US_EASTERN},
    {4, "USA", "Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {4, "USA", "Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {4, "USA", "Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
    {4, "USA", "Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"},
    {4, "USA", "Honolulu", "HST10"},
    {4, "Mexico", "Mexico City", "CST6"},
    {5, "French Guiana", "Cayenne", "<-03>3"},
    {5, "Brazil", "Sao Paulo", "<-03>3"},
    {5, "Argentina", "Buenos Aires", "<-03>3"},
    {5, "Chile", "Santiago", "<-04>4<-03>,M9.1.6/24,M4.1.6/24"},
    {5, "Venezuela", "Caracas", "<-04>4"},
    {5, "Colombia", "Bogota", "<-05>5"},
    {5, "Peru", "Lima", "<-05>5"},
};
constexpr int PLACE_COUNT = sizeof(PLACES) / sizeof(PLACES[0]);

// Une heure anterieure a 2024 : le serveur de temps n'a pas encore repondu
bool synced() { return time(nullptr) > 1700000000; }

// La ville precedente ou suivante du meme continent
int sibling(int index, int step) {
    const uint8_t continent = PLACES[index].continent;
    do {
        index = (index + step + PLACE_COUNT) % PLACE_COUNT;
    } while (PLACES[index].continent != continent);
    return index;
}

// Cle de config de la derniere ville vue sur un continent
String keyOf(int continent) { return "clock" + String(continent); }

// Cette ville, ou a defaut la premiere du continent
int placeOn(int continent) {
    const String saved = Config::getString(keyOf(continent).c_str(), "");
    int first = -1;
    for (int i = 0; i < PLACE_COUNT; i++) {
        if (PLACES[i].continent != continent) continue;
        if (saved == PLACES[i].city) return i;
        if (first < 0) first = i;
    }
    return first;
}

// Retient la ville affichee, et celle de son continent
void remember(int place) {
    Config::set("clockCity", PLACES[place].city);
    Config::set(keyOf(PLACES[place].continent).c_str(), PLACES[place].city);
}

void drawPlace(const Place& place) {
    drawHeader("WORLD CLOCK", CONTINENTS[place.continent]);
    CardputerWifi::buffered(0, 22, 240, 24, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 22 + y, 240, 24, BLACK);
        String name = String(place.country) + " - " + place.city;
        lcd.setFont(&fonts::FreeSansBold9pt7b);
        if (lcd.textWidth(name) > 236) lcd.setFont(&fonts::Font2);
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(name, 120, 26 + y);
        lcd.setFont(&fonts::Font2);
    });
}

// Date et decalage avec l'heure universelle
String dateLine(const tm& local, const tm& utc) {
    char date[16];
    strftime(date, sizeof(date), "%a %d %b", &local);
    int minutes = (local.tm_hour - utc.tm_hour) * 60 + local.tm_min - utc.tm_min;
    if (local.tm_year != utc.tm_year) minutes += local.tm_year > utc.tm_year ? 1440 : -1440;
    else minutes += (local.tm_yday - utc.tm_yday) * 1440;
    char offset[16];
    snprintf(offset, sizeof(offset), "UTC %c%d", minutes < 0 ? '-' : '+', abs(minutes) / 60);
    String line = String(date) + "     " + offset;
    if (abs(minutes) % 60) {
        snprintf(offset, sizeof(offset), "h%02d", abs(minutes) % 60);
        line += offset;
    }
    return line;
}

void drawNow(const Place& place) {
    if (!synced()) {
        CardputerWifi::buffered(0, 48, 240, 68, [&]() {
            auto& lcd = CardputerWifi::gfx();
            const int y = CardputerWifi::dy();
            lcd.fillRect(0, 48 + y, 240, 68, BLACK);
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString("Waiting for the time server...", 120, 70 + y);
        });
        return;
    }
    setenv("TZ", place.zone, 1);
    tzset();
    const time_t now = time(nullptr);
    tm local, utc;
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
    drawTime(48, DIGITS_H + 1, hms(local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec));
    const String line = dateLine(local, utc);
    CardputerWifi::buffered(0, 96, 240, 20, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        lcd.fillRect(0, 96 + y, 240, 20, BLACK);
        lcd.setTextColor(color());
        lcd.drawCentreString(line, 120, 98 + y);
    });
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Left / Right : Change country",
        "Up / Down : Change continent",
        "W : Select a Wi-Fi",
        "Time from the Internet (NTP)",
        "Del : Return to the clock",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

}  // namespace

void runWorldClock() {
    openApp();
    configTime(0, 0, "pool.ntp.org", "time.google.com");

    int place = 0;
    const String saved = Config::getString("clockCity", "Paris");
    for (int i = 0; i < PLACE_COUNT; i++) {
        if (saved == PLACES[i].city) place = i;
    }

    bool help = false, redraw = true, moved = false;
    time_t shown = 0;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del, wifi = false, leave = false;
        for (char c : keys.word) {
            if (isEscape(c)) {
                leave = true;
            } else if (c == 'h' || c == 'H') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
                continue;
            } else if (c == ',' || c == '/') {
                place = sibling(place, c == ',' ? -1 : 1);
                redraw = moved = true;
            } else if (c == ';' || c == '.') {
                const int step = c == ';' ? -1 : 1;
                // On quitte ce continent : sa ville est retenue
                remember(place);
                place = placeOn((PLACES[place].continent + step + CONTINENT_COUNT) % CONTINENT_COUNT);
                redraw = moved = true;
            } else if (c == 'w' || c == 'W') {
                wifi = true;
            }
        }
        if (leave) break;
        if (wifi) {
            CardputerWifi::clearEscape();
            chooseWifi();
            if (CardputerWifi::escaped()) break;
            M5Cardputer.Display.fillScreen(BLACK);
            redraw = true;
        }
        if (closeHelp) {
            help = false;
            redraw = true;
            M5Cardputer.Display.fillScreen(BLACK);
        }
        if (!help) {
            if (redraw) {
                drawPlace(PLACES[place]);
                drawFooter("W : Wi-Fi");
            }
            if (redraw || time(nullptr) != shown) {
                shown = time(nullptr);
                drawNow(PLACES[place]);
            }
            redraw = false;
        }
        delay(10);
    }
    if (moved) remember(place);
}
