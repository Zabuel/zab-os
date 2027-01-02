#include "agenda.h"

#include <ArduinoJson.h>
#include <SD.h>
#include <algorithm>

#include "dates.h"
#include "reminders.h"
#include "storage.h"

namespace Agenda {
namespace {

const char* SAVED = ZAB_CONFIG "/zab-calendar.json";
const char* WRITING = ZAB_CONFIG "/zab-calendar.tmp";

// Le caractere suivant qui compte, 0 a la fin du fichier
char nextChar(Stream& input) {
    char c;
    while (input.readBytes(&c, 1) == 1) {
        if (!isspace(static_cast<unsigned char>(c))) return c;
    }
    return 0;
}

}  // namespace

// Un evenement a la fois : 300 d'un coup ne tiendraient pas en memoire
std::vector<Entry> load(bool* ok) {
    std::vector<Entry> entries;
    if (ok) *ok = true;
    // Coupure pendant un remplacement : seul le nouveau fichier reste
    const char* path = !SD.exists(SAVED) && SD.exists(WRITING) ? WRITING : SAVED;
    if (!SD.exists(path)) return entries;
    bool good = false;
    File file = SD.open(path);
    if (file && file.find("\"events\":[")) {
        good = file.peek() == ']';
        while (!good) {
            // La liste grandit par paliers : sans memoire, on renonce au lieu de redemarrer
            if (entries.size() == entries.capacity()) {
                const size_t wanted = entries.capacity() + 50;
                if (ESP.getMaxAllocHeap() < wanted * sizeof(Entry) + 8192) break;
                entries.reserve(wanted);
            }
            JsonDocument o;
            if (deserializeJson(o, file)) break;
            const Entry e{o["id"] | 0u,     o["name"].as<String>(), o["year"] | 0,        o["month"] | 0,
                          o["day"] | 0,     o["time"] | -1,         o["yearly"] | false, o["google"] | false,
                          o["span"] | uint16_t(0), o["end"] | int16_t(0), o["alarm"] | uint8_t(0)};
            if (e.month >= 1 && e.month <= 12 && e.day >= 1 && e.day <= 31) entries.push_back(e);
            const char next = nextChar(file);
            if (next == ']') good = true;
            else if (next != ',') break;
        }
    }
    if (file) file.close();
    if (!good && ok) *ok = false;
    return entries;
}

// Ecrit a cote, puis remplace : une ecriture ratee laisse l'ancien fichier
bool save(const std::vector<Entry>& entries) {
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(WRITING, FILE_WRITE);
    if (!file) return false;
    bool written = file.print("{\"events\":[") > 0;
    for (size_t i = 0; written && i < entries.size(); i++) {
        const Entry& e = entries[i];
        JsonDocument o;
        o["id"] = e.id;
        o["name"] = e.name;
        o["year"] = e.year;
        o["month"] = e.month;
        o["day"] = e.day;
        o["time"] = e.minutes;
        o["yearly"] = e.yearly;
        if (e.google) o["google"] = true;
        if (e.span) o["span"] = e.span;
        if (e.end) o["end"] = e.end;
        if (e.alarm) o["alarm"] = e.alarm;
        if (i) written = file.print(',') > 0;
        written = written && serializeJson(o, file) > 0;
    }
    written = written && file.print("]}") > 0;
    file.close();
    if (!written) {
        SD.remove(WRITING);
        return false;
    }
    SD.remove(SAVED);
    Reminders::invalidate();  // les alarmes du jour ont peut-etre change
    return SD.rename(WRITING, SAVED);
}

bool add(Entry entry) {
    bool ok;
    std::vector<Entry> entries = load(&ok);
    if (!ok || entries.size() >= KEPT) return false;
    entry.id = 1;
    for (const Entry& e : entries) entry.id = max(entry.id, e.id + 1);
    entries.push_back(entry);
    return save(entries);
}

bool update(const Entry& entry) {
    bool ok;
    std::vector<Entry> entries = load(&ok);
    if (!ok) return false;
    for (Entry& e : entries) {
        if (e.id != entry.id) continue;
        e = entry;
        return save(entries);
    }
    return false;
}

bool remove(uint32_t id) {
    bool ok;
    std::vector<Entry> entries = load(&ok);
    if (!ok) return false;
    for (size_t i = 0; i < entries.size(); i++) {
        if (entries[i].id != id) continue;
        entries.erase(entries.begin() + i);
        return save(entries);
    }
    return false;
}

// Le numero du jour ou un evenement annuel commence cette annee-la
static long yearlyStart(const Entry& e, int year) {
    return Dates::dayNumber(year, e.month, min(e.day, Dates::monthDays(year, e.month)));
}

bool fallsOn(const Entry& e, int year, int month, int day) {
    if (startsOn(e, year, month, day)) return true;
    if (!e.span) return false;
    const long wanted = Dates::dayNumber(year, month, day);
    if (!e.yearly) {
        const long after = wanted - Dates::dayNumber(e.year, e.month, e.day);
        return after > 0 && after <= e.span;
    }
    for (int start = year - 1; start <= year; start++) {  // a cheval sur le Nouvel An
        const long after = wanted - yearlyStart(e, start);
        if (after > 0 && after <= e.span) return true;
    }
    return false;
}

bool startsOn(const Entry& e, int year, int month, int day) {
    if (!e.yearly) return e.year == year && e.month == month && e.day == day;
    return e.month == month && min(e.day, Dates::monthDays(year, month)) == day;
}

long daysUntil(const Entry& e) {
    const tm now = Dates::today();
    const int year = now.tm_year + 1900;
    const long todayNumber = Dates::dayNumber(year, now.tm_mon + 1, now.tm_mday);
    if (!e.yearly) {
        const long left = Dates::dayNumber(e.year, e.month, e.day) - todayNumber;
        return left < 0 && left + e.span >= 0 ? 0 : left;  // en cours : c'est aujourd'hui
    }
    const long since = todayNumber - yearlyStart(e, year - 1);
    if (since >= 0 && since <= e.span) return 0;
    if (todayNumber >= yearlyStart(e, year) && todayNumber - yearlyStart(e, year) <= e.span) return 0;
    for (int next = year;; next++) {
        const long left =
            Dates::dayNumber(next, e.month, min(e.day, Dates::monthDays(next, e.month))) - todayNumber;
        if (left >= 0) return left;
    }
}

String forAssistant(size_t limit, bool* ok) {
    std::vector<Entry> entries = load(ok);
    Serial.printf("agenda : %u entrees, libre %u, bloc %u\n", unsigned(entries.size()), unsigned(ESP.getFreeHeap()),
                  unsigned(ESP.getMaxAllocHeap()));
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.google != b.google) return b.google;
        const long x = daysUntil(a), y = daysUntil(b);
        return x != y ? x < y : a.minutes < b.minutes;
    });
    String out;
    out.reserve(limit + 32);
    for (size_t i = 0; i < entries.size(); i++) {
        const Entry& e = entries[i];
        if (daysUntil(e) < 0) continue;
        char head[40], time[6] = "";
        if (e.minutes >= 0) snprintf(time, sizeof(time), "%02d:%02d", e.minutes / 60, e.minutes % 60);
        snprintf(head, sizeof(head), "%u;%04d-%02d-%02d;%s;%d;", unsigned(e.id), e.year, e.month, e.day, time,
                 e.yearly ? 1 : 0);
        const String line = head + e.name + "\n";
        if (out.length() + line.length() > limit) {
            // Tout n'a pas tenu : on dit a partir de quelle date le PC ne sait plus
            long soonest = daysUntil(e);
            for (size_t j = i + 1; j < entries.size(); j++) {
                const long days = daysUntil(entries[j]);
                if (days >= 0) soonest = min(soonest, days);
            }
            tm date = Dates::today();
            date.tm_mday += soonest;
            date.tm_hour = 12;
            date.tm_isdst = -1;
            mktime(&date);
            char marker[24];
            strftime(marker, sizeof(marker), "#cut;%Y-%m-%d\n", &date);
            out += marker;
            break;
        }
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
                     text.substring(second + 1, third) == "1", false});
}

int importGoogle(const char* path, int& omitted, void (*progress)(int done, int total)) {
    File file = SD.open(path);
    if (!file || !file.find("\"count\":")) return -1;
    const int count = file.parseInt();
    if (!file.find("\"omitted\":")) return -1;
    omitted = file.parseInt();
    if (!file.find("\"events\":[")) return -1;

    bool ok;
    std::vector<Entry> entries = load(&ok);
    if (!ok) return -2;
    entries.erase(std::remove_if(entries.begin(), entries.end(), [](const Entry& e) { return e.google; }),
                  entries.end());
    // Toute la place d'un coup : la liste ne doit plus demenager pendant l'import
    if (ESP.getMaxAllocHeap() < KEPT * sizeof(Entry) + 8192) return -2;
    entries.reserve(KEPT);
    const size_t local = entries.size();  // ceux saisis sur le Cardputer restent
    uint32_t id = 0;
    for (const Entry& e : entries) id = max(id, e.id);

    int parsed = 0, added = 0;
    while (parsed < count) {
        JsonDocument o;
        if (deserializeJson(o, file)) return -1;
        parsed++;
        int year, month, day, hours, minutes;
        const String date = o["date"] | "", time = o["time"] | "";
        const String name = o["name"] | "";
        if (sscanf(date.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || !name.length()) return -1;
        const int at = sscanf(time.c_str(), "%d:%d", &hours, &minutes) == 2 ? hours * 60 + minutes : -1;
        bool known = false;  // deja saisi a la main
        for (size_t i = 0; i < local && !known; i++) {
            known = fallsOn(entries[i], year, month, day) && entries[i].minutes == at &&
                    entries[i].name.equalsIgnoreCase(name);
        }
        if (!known) {
            if (entries.size() >= KEPT_AFTER_IMPORT) {
                omitted++;
            } else {
                entries.push_back(Entry{++id, name, year, month, day, at, false, true});
                added++;
            }
        }
        if (progress) progress(parsed, count);
        if (parsed < count && nextChar(file) != ',') return -1;
    }
    if (nextChar(file) != ']') return -1;  // liste coupee : on ne touche a rien
    Serial.printf("import : %u entrees, libre %u, bloc %u\n", unsigned(entries.size()), unsigned(ESP.getFreeHeap()),
                  unsigned(ESP.getMaxAllocHeap()));
    file.close();
    return save(entries) ? added : -2;
}

}  // namespace Agenda
