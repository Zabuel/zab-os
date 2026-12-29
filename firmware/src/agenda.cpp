#include "agenda.h"

#include <ArduinoJson.h>
#include <SD.h>
#include <algorithm>

#include "dates.h"
#include "storage.h"

namespace Agenda {
namespace {

const char* SAVED = ZAB_CONFIG "/zab-calendar.json";

}  // namespace

std::vector<Entry> load() {
    std::vector<Entry> entries;
    File file = SD.open(SAVED);
    if (!file) return entries;
    JsonDocument document;
    if (!deserializeJson(document, file)) {
        for (JsonObject o : document["events"].as<JsonArray>()) {
            const Entry e{o["id"] | 0u,     o["name"].as<String>(), o["year"] | 0,      o["month"] | 0,
                          o["day"] | 0,     o["time"] | -1,         o["yearly"] | false};
            if (e.month >= 1 && e.month <= 12 && e.day >= 1 && e.day <= 31) entries.push_back(e);
        }
    }
    file.close();
    return entries;
}

bool save(const std::vector<Entry>& entries) {
    JsonDocument document;
    JsonArray array = document["events"].to<JsonArray>();
    for (const Entry& e : entries) {
        JsonObject o = array.add<JsonObject>();
        o["id"] = e.id;
        o["name"] = e.name;
        o["year"] = e.year;
        o["month"] = e.month;
        o["day"] = e.day;
        o["time"] = e.minutes;
        o["yearly"] = e.yearly;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(SAVED, FILE_WRITE);
    if (!file) return false;
    const bool written = serializeJson(document, file) > 0;
    file.close();
    return written;
}

bool add(Entry entry) {
    std::vector<Entry> entries = load();
    if (entries.size() >= KEPT) return false;
    entry.id = 1;
    for (const Entry& e : entries) entry.id = max(entry.id, e.id + 1);
    entries.push_back(entry);
    return save(entries);
}

bool remove(uint32_t id) {
    std::vector<Entry> entries = load();
    for (size_t i = 0; i < entries.size(); i++) {
        if (entries[i].id != id) continue;
        entries.erase(entries.begin() + i);
        return save(entries);
    }
    return false;
}

bool fallsOn(const Entry& e, int year, int month, int day) {
    if (!e.yearly) return e.year == year && e.month == month && e.day == day;
    return e.month == month && min(e.day, Dates::monthDays(year, month)) == day;
}

long daysUntil(const Entry& e) {
    const tm now = Dates::today();
    const int year = now.tm_year + 1900;
    const long todayNumber = Dates::dayNumber(year, now.tm_mon + 1, now.tm_mday);
    if (!e.yearly) return Dates::dayNumber(e.year, e.month, e.day) - todayNumber;
    for (int next = year;; next++) {
        const long left =
            Dates::dayNumber(next, e.month, min(e.day, Dates::monthDays(next, e.month))) - todayNumber;
        if (left >= 0) return left;
    }
}

String forAssistant(size_t limit) {
    std::vector<Entry> entries = load();
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        const long x = daysUntil(a), y = daysUntil(b);
        return x != y ? x < y : a.minutes < b.minutes;
    });
    String out;
    for (const Entry& e : entries) {
        if (daysUntil(e) < 0) continue;
        char head[40], time[6] = "";
        if (e.minutes >= 0) snprintf(time, sizeof(time), "%02d:%02d", e.minutes / 60, e.minutes % 60);
        snprintf(head, sizeof(head), "%u;%04d-%02d-%02d;%s;%d;", unsigned(e.id), e.year, e.month, e.day, time,
                 e.yearly ? 1 : 0);
        const String line = head + e.name + "\n";
        if (out.length() + line.length() > limit) break;
        out += line;
    }
    return out;
}

bool addFromText(const String& text) {
    int year, month, day;
    if (sscanf(text.c_str(), "%d-%d-%d", &year, &month, &day) != 3) return false;
    const int first = text.indexOf(';'), second = text.indexOf(';', first + 1), third = text.indexOf(';', second + 1);
    if (first < 0 || second < 0 || third < 0 || month < 1 || month > 12 || day < 1 || day > 31) return false;
    const String time = text.substring(first + 1, second);
    int hours, minutes, at = -1;
    if (sscanf(time.c_str(), "%d:%d", &hours, &minutes) == 2) at = hours * 60 + minutes;
    String name = text.substring(third + 1);
    name.trim();
    if (!name.length()) return false;
    return add(Entry{0, name.substring(0, MAX_NAME * 2), year, month, day, at,
                     text.substring(second + 1, third) == "1"});
}

}  // namespace Agenda
