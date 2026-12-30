#include "dates.h"
#include "i18n.h"

#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <esp_sntp.h>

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
    static bool synced = false;  // une mise a l'heure reussie depuis le demarrage
    const String zone = Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3");
    setenv("TZ", zone.c_str(), 1);
    tzset();
    if (synced) return true;
    // L'heure gardee en memoire peut etre fausse : Internet la confirme
    const bool known = time(nullptr) > 1700000000;
    if (!ensureWifi()) return known;
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setTextColor(DARKGREY);
    M5Cardputer.Display.drawCentreString(tr("Getting the date..."), 120, 60);
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    configTzTime(zone.c_str(), "pool.ntp.org", "time.google.com");
    const uint32_t start = millis();
    while (!synced && millis() - start < 8000) {
        delay(100);
        synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
    }
    if (synced || known) return true;
    CardputerWifi::showAndWait(title, "No time server");
    return false;
}

}  // namespace Dates
