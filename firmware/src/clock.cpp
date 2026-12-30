// Horloge mondiale : heure prise sur Internet (NTP), puis convertie avec la regle
// de fuseau et d'heure d'ete de chaque ville.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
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

const char* const CONTINENTS[] = {N_("Europe"), N_("Africa"), N_("Asia"), N_("Oceania"),
                                  N_("North America"), N_("South America")};
constexpr int CONTINENT_COUNT = sizeof(CONTINENTS) / sizeof(CONTINENTS[0]);

#define EU_CENTRAL "CET-1CEST,M3.5.0,M10.5.0/3"
#define US_EASTERN "EST5EDT,M3.2.0,M11.1.0"

const Place PLACES[] = {
    {0, N_("France"), N_("Paris"), EU_CENTRAL},
    {0, N_("Belgium"), N_("Brussels"), EU_CENTRAL},
    {0, N_("Switzerland"), N_("Zurich"), EU_CENTRAL},
    {0, N_("Germany"), N_("Berlin"), EU_CENTRAL},
    {0, N_("Italy"), N_("Rome"), EU_CENTRAL},
    {0, N_("Spain"), N_("Madrid"), EU_CENTRAL},
    {0, N_("United Kingdom"), N_("London"), "GMT0BST,M3.5.0/1,M10.5.0"},
    {0, N_("Portugal"), N_("Lisbon"), "WET0WEST,M3.5.0/1,M10.5.0"},
    {0, N_("Iceland"), N_("Reykjavik"), "GMT0"},
    {0, N_("Greece"), N_("Athens"), "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {0, N_("Turkey"), N_("Istanbul"), "<+03>-3"},
    {0, N_("Russia"), N_("Moscow"), "MSK-3"},
    {1, N_("Senegal"), N_("Dakar"), "GMT0"},
    {1, N_("Algeria"), N_("Algiers"), "CET-1"},
    {1, N_("Tunisia"), N_("Tunis"), "CET-1"},
    {1, N_("Nigeria"), N_("Lagos"), "WAT-1"},
    {1, N_("Egypt"), N_("Cairo"), "EET-2EEST,M4.5.5/0,M10.5.4/24"},
    {1, N_("South Africa"), N_("Johannesburg"), "SAST-2"},
    {1, N_("Kenya"), N_("Nairobi"), "EAT-3"},
    {1, N_("Reunion"), N_("Saint-Denis"), "<+04>-4"},
    {2, N_("Israel"), N_("Jerusalem"), "IST-2IDT,M3.4.4/26,M10.5.0"},
    {2, N_("Saudi Arabia"), N_("Riyadh"), "<+03>-3"},
    {2, N_("Emirates"), N_("Dubai"), "<+04>-4"},
    {2, N_("India"), N_("New Delhi"), "IST-5:30"},
    {2, N_("Nepal"), N_("Kathmandu"), "<+0545>-5:45"},
    {2, N_("Thailand"), N_("Bangkok"), "<+07>-7"},
    {2, N_("Vietnam"), N_("Hanoi"), "<+07>-7"},
    {2, N_("China"), N_("Beijing"), "CST-8"},
    {2, N_("Singapore"), N_("Singapore"), "<+08>-8"},
    {2, N_("South Korea"), N_("Seoul"), "KST-9"},
    {2, N_("Japan"), N_("Tokyo"), "JST-9"},
    {3, N_("Australia"), N_("Perth"), "AWST-8"},
    {3, N_("Australia"), N_("Adelaide"), "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
    {3, N_("Australia"), N_("Sydney"), "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {3, N_("New Caledonia"), N_("Noumea"), "<+11>-11"},
    {3, N_("New Zealand"), N_("Auckland"), "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {3, N_("French Polynesia"), N_("Tahiti"), "<-10>10"},
    {4, N_("Canada"), N_("Montreal"), US_EASTERN},
    {4, N_("Guadeloupe"), N_("Pointe-a-Pitre"), "AST4"},
    {4, N_("USA"), N_("New York"), US_EASTERN},
    {4, N_("USA"), N_("Chicago"), "CST6CDT,M3.2.0,M11.1.0"},
    {4, N_("USA"), N_("Denver"), "MST7MDT,M3.2.0,M11.1.0"},
    {4, N_("USA"), N_("Los Angeles"), "PST8PDT,M3.2.0,M11.1.0"},
    {4, N_("USA"), N_("Anchorage"), "AKST9AKDT,M3.2.0,M11.1.0"},
    {4, N_("USA"), N_("Honolulu"), "HST10"},
    {4, N_("Mexico"), N_("Mexico City"), "CST6"},
    {5, N_("French Guiana"), N_("Cayenne"), "<-03>3"},
    {5, N_("Brazil"), N_("Sao Paulo"), "<-03>3"},
    {5, N_("Argentina"), N_("Buenos Aires"), "<-03>3"},
    {5, N_("Chile"), N_("Santiago"), "<-04>4<-03>,M9.1.6/24,M4.1.6/24"},
    {5, N_("Venezuela"), N_("Caracas"), "<-04>4"},
    {5, N_("Colombia"), N_("Bogota"), "<-05>5"},
    {5, N_("Peru"), N_("Lima"), "<-05>5"},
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
        String name = String(tr(place.country)) + " - " + tr(place.city);
        lcd.setFont(&Fonts::bold9);
        if (lcd.textWidth(name) > 236) lcd.setFont(&Fonts::small);
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(name, 120, 26 + y);
        lcd.setFont(&Fonts::small);
    });
}

// Date et decalage avec l'heure universelle
String dateLine(const tm& local, const tm& utc) {
    const String date = I18n::dateText(local.tm_wday, local.tm_mday, local.tm_mon);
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
            lcd.drawCentreString(tr("Waiting for the time server..."), 120, 70 + y);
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
