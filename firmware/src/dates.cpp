#include "dates.h"

#include <M5Cardputer.h>
#include <CardputerWifiUI.h>

#include "apps.h"
#include "config.h"

namespace Dates {

int monthDays(int year, int month) {
    static const int DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100) || year % 400 == 0;
    return DAYS[month - 1] + (month == 2 && leap ? 1 : 0);
}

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

bool readClock(const char* title) {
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
    CardputerWifi::showAndWait(title, "No time server");
    return false;
}

}  // namespace Dates
