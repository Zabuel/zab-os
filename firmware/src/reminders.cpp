#include "reminders.h"

#include <CardputerWifiUI.h>
#include <WiFi.h>
#include <algorithm>
#include <vector>

#include "agenda.h"
#include "appflags.h"
#include "config.h"
#include "dates.h"

namespace Reminders {

#if HAS_Calendar

namespace {

constexpr int DAYS = 3;  // aujourd'hui et les deux suivants, pour un Cardputer laisse allume
constexpr int ALL_DAY_AT = 9 * 60;  // un evenement de la journee sonne a 9 h
constexpr size_t KEPT = 16;
constexpr time_t KNOWN = 1700000000;  // en dessous : l'heure n'est pas reglee

std::vector<Due> pending;  // les plus proches en tete
bool stale = true;
int readOn = -1;  // jour de la derniere lecture

void add(const Agenda::Entry& e, tm day, int minutes, int before, time_t now) {
    day.tm_hour = 0;
    day.tm_min = minutes - before;  // mktime reporte sur le jour d'avant s'il le faut
    day.tm_sec = 0;
    day.tm_isdst = -1;
    Due due = {};
    due.when = mktime(&day);
    if (due.when < now - 30) return;  // passee : on ne la rejoue pas
    strlcpy(due.title, e.name.c_str(), sizeof(due.title));
    if (e.minutes >= 0) snprintf(due.at, sizeof(due.at), "%02d:%02d", e.minutes / 60, e.minutes % 60);
    pending.push_back(due);
}

void read() {
    pending.clear();
    const time_t now = time(nullptr);
    const std::vector<Agenda::Entry> entries = Agenda::load();
    for (const Agenda::Entry& e : entries) {
        if (!(e.alarm & Agenda::ALARM_ON)) continue;
        for (int offset = 0; offset < DAYS; offset++) {
            tm day = Dates::today();
            day.tm_mday += offset;
            day.tm_hour = 12;
            day.tm_isdst = -1;
            mktime(&day);
            if (!Agenda::startsOn(e, day.tm_year + 1900, day.tm_mon + 1, day.tm_mday)) continue;
            if (e.minutes < 0) {
                add(e, day, ALL_DAY_AT, 0, now);
                continue;
            }
            static const struct {
                uint8_t bit;
                int minutes;
            } BEFORE[] = {{Agenda::ALARM_60, 60}, {Agenda::ALARM_30, 30}, {Agenda::ALARM_15, 15}, {Agenda::ALARM_5, 5}};
            bool any = false;
            for (const auto& before : BEFORE) {
                if (!(e.alarm & before.bit)) continue;
                add(e, day, e.minutes, before.minutes, now);
                any = true;
            }
            if (!any) add(e, day, e.minutes, 0, now);
        }
        // Ne garder que les plus proches : la liste reste petite meme avec un agenda charge
        std::sort(pending.begin(), pending.end(), [](const Due& a, const Due& b) { return a.when < b.when; });
        if (pending.size() > KEPT) pending.resize(KEPT);
    }
}

}  // namespace

void invalidate() { stale = true; }

void tick() {
    static bool asked = false;  // mise a l'heure demandee au demarrage
    const time_t now = time(nullptr);
    if (now < KNOWN) {
        // Demande l'heure sans attendre : la lecture se fera quand elle sera arrivee
        if (!asked && WiFi.status() == WL_CONNECTED) {
            asked = true;
            configTzTime(Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3").c_str(), "pool.ntp.org",
                         "time.google.com");
        }
        return;
    }
    tm date = Dates::today();
    if (!stale && date.tm_yday == readOn) return;
    if (!CardputerWifi::beginSD()) return;
    setenv("TZ", Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3").c_str(), 1);
    tzset();
    date = Dates::today();
    stale = false;
    readOn = date.tm_yday;
    read();
}

bool take(Due& due) {
    if (pending.empty() || time(nullptr) < pending.front().when) return false;
    due = pending.front();
    pending.erase(pending.begin());
    return true;
}

uint32_t nextDue() {
    if (pending.empty()) return UINT32_MAX;
    const time_t left = pending.front().when - time(nullptr);
    return left > 1 ? uint32_t(left) : 1;
}

#else  // sans Calendar dans le firmware : pas d'alarmes d'evenements

void invalidate() {}
void tick() {}
bool take(Due&) { return false; }
uint32_t nextDue() { return UINT32_MAX; }

#endif

}  // namespace Reminders
